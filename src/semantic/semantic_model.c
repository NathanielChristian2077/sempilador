#include "semantic_internal.h"
#include <stdlib.h>
#include <string.h>

static void *allocate(void *context, size_t bytes)
{
    (void)context;
    return malloc(bytes);
}
static void release(void *context, void *memory)
{
    (void)context;
    free(memory);
}
/* SymbolAllocator permits release(NULL); ParserAllocator does not require it. */
static void *symbol_allocate(void *context, size_t bytes)
{
    SemanticModel *m = context;
    return m->allocator.allocate(m->allocator.context, bytes);
}
static void symbol_release(void *context, void *memory)
{
    SemanticModel *m = context;
    if (memory)
        m->allocator.release(m->allocator.context, memory);
}
void semantic_stop(SemanticModel *m, SemanticStatus status)
{
    if (m->stopped)
        return;
    SemanticResult *r = &m->result;
    r->status = status;
    SemanticDiagnosticCode code = status == SEMANTIC_NO_MEMORY        ? SEM_DIAG_RESOURCE_MEMORY
                                  : status == SEMANTIC_LIMIT_EXCEEDED ? SEM_DIAG_RESOURCE_LIMIT
                                                                      : SEM_DIAG_INVALID_AST;
    r->diagnostics[r->diagnostic_count++] =
        (SemanticDiagnostic){.code = code, .node = AST_NODE_NONE, .related = AST_NODE_NONE};
    if (r->diagnostic_count == SEMANTIC_MAX_DIAGNOSTICS)
        r->limit_reached = true;
    m->stopped = true;
}
SemanticInfo *semantic_info(SemanticModel *m, NodeId id)
{
    return &m->entries[id].info;
}
void semantic_report(SemanticModel *m, NodeId id, SemanticDiagnosticCode code, NodeId related,
                     SourceSpan span)
{
    SemanticInfo *info = semantic_info(m, id);
    info->state = SEM_ERROR;
    if (m->stopped)
        return;
    SemanticResult *r = &m->result;
    r->status = SEMANTIC_ERRORS;
    r->diagnostics[r->diagnostic_count++] = (SemanticDiagnostic){code, id, span, related};
    if (r->diagnostic_count == SEMANTIC_MAX_DIAGNOSTICS) {
        r->limit_reached = true;
        m->stopped = true;
    }
}
/* ParserAllocator has no realloc. Keep the old storage on failure. */
static void *grow_array(SemanticModel *m, void *old, size_t count, size_t *capacity,
                        size_t needed, size_t width)
{
    size_t limit = SIZE_MAX / width;
    if (needed > limit) {
        semantic_stop(m, SEMANTIC_LIMIT_EXCEEDED);
        return NULL;
    }
    size_t next = *capacity > limit / 2 ? limit : *capacity * 2;
    if (next < needed)
        next = needed;
    void *grown = m->allocator.allocate(m->allocator.context, next * width);
    if (!grown) {
        semantic_stop(m, SEMANTIC_NO_MEMORY);
        return NULL;
    }
    if (old) {
        memcpy(grown, old, count * width);
        m->allocator.release(m->allocator.context, old);
    }
    *capacity = next;
    return grown;
}

static bool sync_entries(SemanticModel *m, const Ast *ast)
{
    size_t count = ast_count(ast);
    if (ast_status(ast) != PARSE_OK || count < m->count) {
        semantic_stop(m, SEMANTIC_INVALID_INPUT);
        return false;
    }
    if (count > m->capacity) {
        SemanticEntry *entries = grow_array(m, m->entries, m->count, &m->capacity,
                                            count, sizeof(*entries));
        if (!entries)
            return false;
        m->entries = entries;
    }
    for (size_t i = m->count; i < count; ++i) {
        AstKind k = ast_node(ast, i)->kind;
        bool typed = k == AST_FUNCTION_DECL || k == AST_PARAM_DECL || k == AST_VAR_DECL ||
                     (k >= AST_INT_LITERAL && k <= AST_CALL);
        m->entries[i] =
            (SemanticEntry){.info = {.state = SEM_UNANALYZED,
                                     .type_state = typed ? SEM_UNANALYZED : SEM_NOT_APPLICABLE,
                                     .symbol = SYMBOL_ID_NONE,
                                     .scope = SCOPE_ID_NONE}};
    }
    m->count = count;
    return true;
}

SemanticStatus semantic_model_begin(const ParserAllocator *allocator, SemanticModel **out)
{
    if (!out)
        return SEMANTIC_INVALID_INPUT;
    *out = NULL;
    ParserAllocator mem = allocator ? *allocator : (ParserAllocator){0};
    if ((mem.allocate == NULL) != (mem.release == NULL))
        return SEMANTIC_INVALID_INPUT;
    if (!mem.allocate)
        mem = (ParserAllocator){NULL, allocate, release};
    SemanticModel *m = mem.allocate(mem.context, sizeof(*m));
    if (!m)
        return SEMANTIC_NO_MEMORY;
    *m = (SemanticModel){.allocator = mem};
    *out = m;
    SymbolAllocator sa = {m, symbol_allocate, symbol_release};
    if (!semantic_table_init_with_allocator(&m->symbols, sa))
        semantic_stop(m, SEMANTIC_NO_MEMORY);
    return m->result.status;
}

void semantic_model_register_function(SemanticModel *m, const Ast *ast, NodeId id)
{
    if (!m || m->stopped)
        return;
    const AstNode *function = ast_node(ast, id);
    if (m->bodies_checked || !function || function->kind != AST_FUNCTION_DECL) {
        semantic_stop(m, SEMANTIC_INVALID_INPUT);
        return;
    }
    if (!sync_entries(m, ast))
        return;
    if (m->function_count == m->function_capacity) {
        NodeId *functions = grow_array(m, m->functions, m->function_count, &m->function_capacity,
                                       m->function_count + 1, sizeof(*functions));
        if (!functions)
            return;
        m->functions = functions;
    }
    m->functions[m->function_count++] = id;
    m->ast = ast;
    semantic_check_signature(m, id);
    m->ast = NULL;
}

void semantic_model_check_functions(SemanticModel *m, const Ast *ast)
{
    if (!m || m->bodies_checked)
        return;
    m->bodies_checked = true;
    if (m->stopped || !sync_entries(m, ast))
        return;
    m->ast = ast;
    for (size_t i = 0; i < m->function_count && !m->stopped; ++i)
        semantic_check_body(m, m->functions[i]);
    m->ast = NULL;
}

SemanticResult semantic_model_finish(SemanticModel *m, const Ast *ast)
{
    if (!m || !m->bodies_checked || m->ast || ast_status(ast) != PARSE_OK ||
        ast_root(ast) == AST_NODE_NONE)
        return (SemanticResult){.status = SEMANTIC_INVALID_INPUT};

    m->ast = ast;
    /* A diagnostic limit may leave nodes unchecked. Keep their default entries. */
    if ((!m->stopped || m->result.status == SEMANTIC_ERRORS) && sync_entries(m, ast))
        semantic_check_program(m);
    m->result.complete = !m->stopped;
    return m->result;
}

SemanticResult semantic_analyze(const Ast *ast, const ParserAllocator *allocator,
                                SemanticModel **out)
{
    SemanticResult invalid = {.status = SEMANTIC_INVALID_INPUT};
    if (!out)
        return invalid;
    *out = NULL;
    if (ast_status(ast) != PARSE_OK || ast_root(ast) == AST_NODE_NONE)
        return invalid;

    SemanticStatus status = semantic_model_begin(allocator, out);
    SemanticModel *m = *out;
    if (status != SEMANTIC_OK)
        return m ? m->result : (SemanticResult){.status = status};

    const AstNode *program = ast_node(ast, ast_root(ast));
    AstList functions = program->as.program.functions;
    for (size_t i = 0; i < functions.count && !m->stopped; ++i)
        semantic_model_register_function(m, ast, functions.items[i]);
    semantic_model_check_functions(m, ast);
    return semantic_model_finish(m, ast);
}
const SemanticResult *semantic_model_result(const SemanticModel *m)
{
    return m ? &m->result : NULL;
}
const SemanticInfo *semantic_model_info(const SemanticModel *m, NodeId id)
{
    return m && m->entries && id < m->count ? &m->entries[id].info : NULL;
}
const SemanticTable *semantic_model_symbols(const SemanticModel *m)
{
    return m ? &m->symbols : NULL;
}
bool semantic_model_valid(const SemanticModel *m)
{
    return m && m->result.complete && m->result.status == SEMANTIC_OK;
}
void semantic_model_destroy(SemanticModel *m)
{
    if (!m)
        return;
    if (m->entries) {
        for (size_t i = 0; i < m->count; ++i)
            if (m->entries[i].dimensions)
                m->allocator.release(m->allocator.context, m->entries[i].dimensions);
        m->allocator.release(m->allocator.context, m->entries);
    }
    if (m->functions)
        m->allocator.release(m->allocator.context, m->functions);
    semantic_table_free(&m->symbols);
    m->allocator.release(m->allocator.context, m);
}
const char *semantic_diagnostic_message(SemanticDiagnosticCode code)
{
    static const char *const messages[] = {"dimensao invalida ou tamanho excedido",
                                           "declaracao duplicada",
                                           "identificador nao declarado",
                                           "identificador nao e variavel ou parametro",
                                           "identificador nao e funcao",
                                           "operandos incompativeis com operador",
                                           "tipos incompativeis na atribuicao",
                                           "condicao deve ser boolean",
                                           "quantidade de argumentos incorreta",
                                           "tipo de argumento incompativel",
                                           "tipo de retorno incompativel",
                                           "funcao pode terminar sem retornar",
                                           "indice deve ser int",
                                           "quantidade de indices incompativel",
                                           "indice constante fora dos limites",
                                           "destino incompativel com scanf",
                                           "tipo incompativel com println",
                                           "literal fora do intervalo",
                                           "divisor constante igual a zero",
                                           "divisao ou resto inteiro fora do intervalo",
                                           "memoria insuficiente na analise semantica",
                                           "limite de recursos da analise semantica",
                                           "entrada invalida para analise semantica"};
    return (unsigned)code < sizeof(messages) / sizeof(*messages)
               ? messages[code]
               : "diagnostico semantico desconhecido";
}
