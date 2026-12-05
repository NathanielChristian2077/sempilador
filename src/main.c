#include "source/source.h"
#include "token/token.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "symbol/symbol.h"
#include "codegen/codegen.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

static const char *const token_spelling[] = {
    [TOK_EOF]       = "fim de arquivo",
    [TOK_INVALID]   = "token invalido",
    [TOK_ID]        = "identificador",
    [TOK_NUM_INT]   = "numero inteiro",
    [TOK_NUM_DEC]   = "numero decimal",
    [TOK_TEXTO]     = "texto",
    [TOK_INT]       = "'int'",
    [TOK_FLOAT]     = "'float'",
    [TOK_CHAR]      = "'char'",
    [TOK_BOOLEAN]   = "'boolean'",
    [TOK_VOID]      = "'void'",
    [TOK_IF]        = "'if'",
    [TOK_ELSE]      = "'else'",
    [TOK_FOR]       = "'for'",
    [TOK_WHILE]     = "'while'",
    [TOK_SCANF]     = "'scanf'",
    [TOK_PRINTLN]   = "'println'",
    [TOK_MAIN]      = "'main'",
    [TOK_RETURN]    = "'return'",
    [TOK_FUNC]      = "'func'",
    [TOK_ASSIGN]    = "'='",
    [TOK_PLUS]      = "'+'",
    [TOK_MINUS]     = "'-'",
    [TOK_STAR]      = "'*'",
    [TOK_SLASH]     = "'/'",
    [TOK_PERCENT]   = "'%'",
    [TOK_AND]       = "'&&'",
    [TOK_OR]        = "'||'",
    [TOK_NOT]       = "'!'",
    [TOK_COMP]      = "operador relacional",
    [TOK_LPAREN]    = "'('",
    [TOK_RPAREN]    = "')'",
    [TOK_LBRACKET]  = "'['",
    [TOK_RBRACKET]  = "']'",
    [TOK_LBRACE]    = "'{'",
    [TOK_RBRACE]    = "'}'",
    [TOK_COMMA]     = "','",
    [TOK_SEMICOLON] = "';'",
    [TOK_COMMENT]   = "comentario"
};

/* Keep the CLI listing and diagnostic lexemes while parsing each token once. */
static bool append_token(Token **tokens, size_t *count, size_t *capacity, Token token)
{
    if (*count == *capacity) {
        if (*capacity > SIZE_MAX / 2 / sizeof(Token))
            return false;
        size_t next = *capacity ? *capacity * 2 : 256;
        Token *grown = realloc(*tokens, next * sizeof(*grown));
        if (grown == NULL)
            return false;
        *tokens = grown;
        *capacity = next;
    }
    (*tokens)[(*count)++] = token;
    return true;
}

static void analyze_ast_event(void *context, ParserAstEvent event, const Ast *ast, NodeId node)
{
    SemanticModel *model = context;
    switch (event) {
    case PARSER_AST_FUNCTION_COMPLETE:
        semantic_model_register_function(model, ast, node);
        break;
    case PARSER_AST_MAIN_STARTED:
        semantic_model_check_functions(model, ast);
        break;
    }
}

static bool read_program(const SourceBuffer *source, SemanticModel *model, Token **tokens,
                         size_t *count, ParseResult *result, Ast **ast)
{
    ParserStream *parser = NULL;
    if (parser_stream_create_ast(&parser, NULL, 0) != PARSE_OK)
        return false;
    parser_stream_set_ast_observer(parser, analyze_ast_event, model);

    Lexer lexer;
    lexer_init(&lexer, source->data, source->length);
    size_t capacity = 0;
    ParserFlow flow = PARSER_NEED_TOKEN;
    Token token;
    do {
        token = lexer_next(&lexer);
        if (!append_token(tokens, count, &capacity, token)) {
            parser_stream_destroy(parser);
            return false;
        }
        if (flow == PARSER_NEED_TOKEN)
            flow = parser_stream_feed(parser, token).flow;
    } while (token.kind != TOK_EOF);

    parser_stream_finish(parser);
    *ast = parser_stream_take_ast(parser);
    *result = *parser_stream_result(parser);
    parser_stream_destroy(parser);
    return true;
}

static void print_tokens(const Token *tokens, size_t count, FILE *stream)
{
    fprintf(stream, "Tokens (%zu)\n", count);
    for (size_t i = 0; i < count; ++i) {
        fprintf(stream, "%5" PRIu32 ":%-4" PRIu32 " %-14s ",
                tokens[i].line, tokens[i].column, token_kind_name(tokens[i].kind));
        fwrite(tokens[i].begin, 1, tokens[i].length, stream);
        fputc('\n', stream);
    }
}

static void print_diagnostic(const ParseDiagnostic *error, const Token *tokens,
                             size_t count, FILE *stream)
{
    if (error->has_location)
        fprintf(stream, "Linha %" PRIu32 ", coluna %" PRIu32 ": ", error->line, error->column);
    if (error->status == PARSE_NO_MEMORY || error->status == PARSE_LIMIT_EXCEEDED) {
        fprintf(stream, "%s.\n", error->status == PARSE_NO_MEMORY
                    ? "memoria insuficiente na analise sintatica"
                    : "limite de recursos da analise sintatica excedido");
        return;
    }
    if (error->status == PARSE_INVALID_INPUT) {
        fprintf(stream, "entrada invalida para o parser.\n");
        return;
    }
    if (error->status == PARSE_LEXICAL_ERROR) {
        fprintf(stream, "erro lexico");
    } else {
        fprintf(stream, "esperado ");
        bool first = true;
        for (size_t kind = TOK_EOF; kind <= TOK_COMMENT; ++kind) {
            if (!error->expected[kind])
                continue;
            fprintf(stream, "%s%s", first ? "" : ", ", token_spelling[kind]);
            first = false;
        }
    }
    /* found is only a safe index after validating the category. */
    if (error->has_found && error->token_index < count &&
        (unsigned)error->found <= (unsigned)TOK_COMMENT) {
        const Token *token = &tokens[error->token_index];
        fprintf(stream, ", encontrado %s", token_spelling[error->found]);
        if (token->length > 0 && error->found != TOK_EOF) {
            fprintf(stream, " \"");
            fwrite(token->begin, 1, token->length, stream);
            fputc('"', stream);
        }
    }
    fprintf(stream, ".\n");
}

static void print_result(const ParseResult *result, const Token *tokens,
                         size_t count, FILE *stream)
{
    if (result->status == PARSE_OK) {
        fprintf(stream, "Analise sintatica: programa valido.\n");
        return;
    }
    fprintf(stream, "Analise sintatica: %zu erro(s).\n", result->diagnostic_count);
    for (size_t i = 0; i < result->diagnostic_count; ++i)
        print_diagnostic(&result->diagnostics[i], tokens, count, stream);
    if (result->limit_reached)
        fprintf(stream, "Limite de %d diagnosticos atingido.\n", PARSE_MAX_DIAGNOSTICS);
}

static void print_semantic(const SemanticResult *result, FILE *stream)
{
    if (result->status == SEMANTIC_OK) {
        fprintf(stream, "Analise semantica: programa valido.\n");
        return;
    }
    fprintf(stream, "Analise semantica: %zu erro(s).\n", result->diagnostic_count);
    for (size_t i = 0; i < result->diagnostic_count; ++i) {
        const SemanticDiagnostic *error = &result->diagnostics[i];
        if (error->span.line > 0)
            fprintf(stream, "Linha %" PRIu32 ", coluna %" PRIu32 ": ", error->span.line,
                    error->span.column);
        fprintf(stream, "%s.\n", semantic_diagnostic_message(error->code));
    }
    if (result->limit_reached)
        fprintf(stream, "Limite de %d diagnosticos atingido.\n", SEMANTIC_MAX_DIAGNOSTICS);
}

/* The .ll goes next to the input: replace its extension, or append one. */
static char *default_output(const char *input)
{
    size_t stem = strlen(input);
    for (size_t i = stem; i > 0; --i) {
        if (input[i - 1] == '/' || input[i - 1] == '\\')
            break;
        if (input[i - 1] == '.') {
            stem = i - 1;
            break;
        }
    }
    char *path = malloc(stem + sizeof(".ll"));
    if (path != NULL) {
        memcpy(path, input, stem);
        memcpy(path + stem, ".ll", sizeof(".ll"));
    }
    return path;
}

static bool write_ir(const Ast *ast, const SemanticModel *model, const char *output, bool quiet)
{
    FILE *out = source_open_file(output, true);
    bool valid = out != NULL && codegen_emit(ast, model, out);
    if (out != NULL && fclose(out) != 0)
        valid = false;
    if (valid) {
        if (!quiet)
            printf("Codigo LLVM gerado em %s\n", output);
    } else
        fprintf(stderr, "Nao foi possivel gravar '%s'.\n", output);
    return valid;
}

static int compile(int argc, char **argv)
{
    bool quiet = argc > 1 && strcmp(argv[1], "--quiet") == 0;
    if (quiet) {
        --argc;
        ++argv;
    }
    if (argc != 2 && argc != 3) {
        fprintf(stderr, "uso: %s <arquivo> [saida.ll]\n", argv[0]);
        return EXIT_FAILURE;
    }

    SourceBuffer source;
    SourceResult loaded = source_load(argv[1], &source);
    if (loaded != SOURCE_OK) {
        fprintf(stderr, "Nao foi possivel ler '%s' (codigo %d).\n", argv[1], loaded);
        return EXIT_FAILURE;
    }

    size_t count = 0;
    Token *tokens = NULL;
    Ast *ast = NULL;
    ParseResult result;
    SemanticModel *model = NULL;
    SemanticStatus begin = semantic_model_begin(NULL, &model);
    SymbolTable table;
    if (!read_program(&source, model, &tokens, &count, &result, &ast) ||
        !symbol_table_init(&table)) {
        fprintf(stderr, "Memoria insuficiente.\n");
        semantic_model_destroy(model);
        ast_destroy(ast);
        free(tokens);
        source_free(&source);
        return EXIT_FAILURE;
    }

    int status = EXIT_FAILURE;
    if (!quiet && !symbol_table_add_tokens(&table, tokens, count)) {
        fprintf(stderr, "Memoria insuficiente.\n");
    } else {
        if (!quiet) {
            print_tokens(tokens, count, stdout);
            putchar('\n');
            symbol_table_print(&table, stdout);
            putchar('\n');
        }
        if (!quiet || result.status != PARSE_OK)
            print_result(&result, tokens, count, quiet ? stderr : stdout);
        if (result.status == PARSE_OK && ast != NULL) {
            SemanticResult semantic = model ? semantic_model_finish(model, ast)
                                            : (SemanticResult){.status = begin};
            if (!quiet || semantic.status != SEMANTIC_OK)
                print_semantic(&semantic, quiet ? stderr : stdout);
            if (semantic_model_valid(model)) {
                char *output = argc == 3 ? argv[2] : default_output(argv[1]);
                if (output == NULL)
                    fprintf(stderr, "Memoria insuficiente.\n");
                else if (write_ir(ast, model, output, quiet))
                    status = EXIT_SUCCESS;
                if (output != argv[2])
                    free(output);
            }
        }
    }

    symbol_table_free(&table);
    semantic_model_destroy(model);
    ast_destroy(ast);
    free(tokens);
    source_free(&source);
    return status;
}

#ifdef _WIN32
int wmain(int argc, wchar_t **argv)
{
    char **utf8 = calloc((size_t)argc + 1, sizeof(*utf8));
    if (utf8 == NULL) {
        fprintf(stderr, "Memoria insuficiente.\n");
        return EXIT_FAILURE;
    }

    int converted = 0;
    while (converted < argc) {
        int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
                                         argv[converted], -1, NULL, 0, NULL, NULL);
        if (length == 0)
            break;
        utf8[converted] = malloc((size_t)length);
        if (utf8[converted] == NULL ||
            WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, argv[converted], -1,
                                utf8[converted], length, NULL, NULL) == 0)
            break;
        ++converted;
    }

    int status = EXIT_FAILURE;
    if (converted == argc)
        status = compile(argc, utf8);
    else
        fprintf(stderr, "Nao foi possivel converter os argumentos para UTF-8.\n");
    for (int i = 0; i < argc; ++i)
        free(utf8[i]);
    free(utf8);
    return status;
}
#else
int main(int argc, char **argv)
{
    return compile(argc, argv);
}
#endif
