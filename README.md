# sempilador (dor)

Compilador de C-Simplificado implementado em C11. O comando `dor` realiza
análise léxica, sintática e semântica, geração de LLVM IR, otimização
(`opt -O2`) e geração de um executável nativo com Clang.

## Requisitos (Linux)

- GCC ou Clang com suporte a C11;
- GNU Make e Python 3.9 ou superior;
- LLVM (`opt`) e Clang 15 ou superior, preferencialmente da mesma versão principal;
- Linker e biblioteca C nativos.

As ferramentas devem estar disponíveis no `PATH`. O lexer e as tabelas
LL(1) já estão versionados; não é necessário instalar re2c nem regenerar o parser.

## Instalação

Na raiz do repositório:

```sh
make install
export PATH="$HOME/.local/bin:$PATH"
```

A instalação padrão utiliza `~/.local`. Para outro prefixo, utilize
`make install PREFIX=/caminho` e inclua o diretório `bin` correspondente
no `PATH`.

Para utilizar sem instalar, execute `make` e substitua `dor` por `./dor`
a partir da raiz do repositório.

## Uso

Crie um arquivo `programa.csim`:

```c
main() {
    println("Ola, mundo!");
}
```

Compile e execute:

```sh
dor programa.csim
./exe/programa.exe
```

O comando compila o programa, mas não o executa automaticamente. Aceita
arquivos com extensão `.csim` ou `.ccim`.

| Comando | Arquivos produzidos |
| --- | --- |
| `dor programa.csim` | `exe/programa.exe` |
| `dor programa.csim --emit-llvm` | `exe/programa.exe`, `exe/programa.ll` (IR otimizado) |
| `dor programa.csim --debug` | Executável, IR original (`.raw.ll`), IR otimizado (`.ll`) e log (`.log`) |
| `dor programa.csim -o build` | Executável em `build/programa.exe` |
| `dor --help` | Exibe as opções disponíveis |

O diretório de saída é relativo ao diretório de trabalho atual e é criado
automaticamente. As opções podem ser combinadas.

No modo padrão, apenas o executável é publicado. Os arquivos intermediários
são temporários e removidos ao término da compilação. O modo de diagnóstico
preserva a listagem de tokens, a tabela de identificadores e os resultados
das análises no log após uma compilação bem-sucedida.

Erros são reportados no terminal e resultam em código de saída diferente de
zero. Uma falha do frontend, otimizador ou linker não substitui os arquivos
de uma compilação anterior. Arquivos de modos anteriores não são removidos
automaticamente.

**Nota:** no Linux, o executável possui formato ELF; a extensão `.exe`
é apenas uma convenção de nomenclatura.

## Configuração

As variáveis de ambiente `OPT` e `CLANG` permitem selecionar as ferramentas
LLVM. As variáveis de build `CC`, `CFLAGS`, `CPPFLAGS`, `LDFLAGS` e
`LDLIBS` permitem configurar a compilação do frontend.

`make clean` remove o build local do compilador, sem apagar os executáveis
gerados nem a instalação existente.

## Estrutura do repositório

```text
sempilador/
├── src/       # Frontend, AST, análise semântica e geração de IR
├── dor        # Interface de linha de comando e pipeline nativo
├── Makefile   # Build e instalação
├── README.md
└── LICENSE
```

A branch `main` contém a versão de distribuição. A branch
[`final/overkill`](https://github.com/NathanielChristian2077/sempilador/tree/final/overkill)
preserva a versão completa de desenvolvimento, incluindo testes, benchmarks,
geradores e documentação técnica.

## Compatibilidade

A interface atual é destinada ao Linux. A validação integral da nova CLI
com o pipeline LLVM real permanece pendente. O suporte ao Windows 11 será
tratado separadamente e ainda não está validado.
