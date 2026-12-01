# sempilador

Compilador de C-Simplificado em C11. Implementa análise léxica e sintática,
construção da AST, análise semântica, geração de LLVM IR e compilação nativa.

## Requisitos

| Operação | Dependências |
| --- | --- |
| Compilar o sempilador | GCC ou Clang com C11; GNU Make |
| Executar testes sem ferramentas LLVM | Python 3.9 ou superior |
| Verificar e executar o IR nos testes | LLVM com `opt` e `lli`, versão 15 ou superior |
| Gerar executável otimizado | Python 3.9+, `opt` e Clang 15 ou superior, linker e biblioteca C nativos |
| Regenerar ou verificar o lexer | Python; re2c 4.1 |

Os arquivos gerados estão versionados. O build normal utiliza esses arquivos
e não executa re2c ou o gerador do parser.

## Compilação e uso

Na raiz do repositório:

```sh
make
src/bin/sempilador src/test/valid.csim src/bin/valid.ll
```

A CLI aceita `sempilador <entrada> [saida.ll]`. Sem saída explícita, grava o
IR ao lado da entrada. Erros léxicos, sintáticos ou semânticos retornam 1 e
impedem nova geração de IR.

Para executar o IR, use `lli src/bin/valid.ll`.

### Executável otimizado

```sh
make compile FILE=src/test/codegen/arrays.csim
src/bin/native/arrays/arrays < src/test/codegen/arrays.in
```

`make compile` gera o LLVM IR, aplica `opt -O2` para a arquitetura indicada
pelo Clang e faz a linkedição do executável. A saída do exemplo fica em
`src/bin/native/arrays/` com `arrays.ll`, `arrays.opt.ll` e `arrays`. A pasta
de saída segue `BUILD_DIR`, com uma subpasta por nome de arquivo de entrada.
Uma compilação que falha preserva os resultados de uma compilação anterior.
Use a mesma versão principal de `opt` e Clang para compatibilidade do IR.

### Windows

Utilizar GCC/MinGW e GNU Make no `PATH`. No PowerShell ou CMD:

```powershell
mingw32-make SHELL=cmd.exe
.\src\bin\sempilador.exe .\src\test\valid.csim .\src\bin\valid.ll
mingw32-make SHELL=cmd.exe PYTHON=python test-core
```

Se o GNU Make estiver instalado como `make`, substituir `mingw32-make` por
`make`. As receitas nativas não exigem Git Bash ou utilitários Unix.

## Verificação

| Comando na raiz | Escopo |
| --- | --- |
| `make test-core` | Testes C, CLI e geração das tabelas LL(1); dispensa `opt` e `lli` |
| `make test` | Testes do frontend e do gerador, incluindo verificação e execução do LLVM IR |
| `make test-native` | Verifica o IR original e otimizado e compara a saída dos executáveis com a suíte existente |
| `make test-equivalence BASELINE=/caminho/sempilador` | Compara diagnósticos, LLVM IR e execução nativa com o compilador de referência |
| `make test-build-system` | Build limpo sem re2c, timestamps e diagnóstico de lexer ausente |
| `make test-sanitize` | Suíte completa com ASan e UBSan; requer suporte do compilador |
| `make check-generated` | Compara o lexer versionado com a saída do re2c |
| `make clean` | Remove o diretório de compilação |

Para reproduzir a comparação do frontend incremental, compile o commit
`ad4161c` da etapa 3 em outro diretório e passe o caminho absoluto do
executável em `BASELINE`. Use a mesma configuração de build nas duas versões.

`make -C src <alvo>` permanece disponível. Em `make run`, `make run-llvm` e
`make compile`, o caminho de entrada em `FILE` é relativo ao diretório onde
o Make foi chamado. `BUILD_DIR` é relativo a `src`.

Variáveis configuráveis: `CC`, `CFLAGS`, `CPPFLAGS`, `LDFLAGS`, `LDLIBS`,
`BUILD_DIR`, `PYTHON`, `RE2C`, `OPT`, `LLI` e `CLANG`. Ao alterar compilador ou flags,
executar `make clean` ou utilizar outro `BUILD_DIR`.

## Arquivos gerados

Após alterar `src/lexer/lexer.re`, executar `make regen-lexer`. Após alterar
a gramática ou o contrato de tokens, executar `make regen-parser`. Versionar
os arquivos regenerados junto das respectivas fontes.

O CI executa a suíte completa com GCC/Clang e sanitizers no Linux. No Windows,
executa `test-core` e `test-build-system` com GCC/MinGW e CMD.

## Contratos

- [Léxico, tipos e símbolos](docs/etapa2-pessoa1.md)
- [Parser, AST e análise semântica](docs/etapa2-pessoa2.md)
- [Geração LLVM](docs/etapa2-pessoa3.md)
