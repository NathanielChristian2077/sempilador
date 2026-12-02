# dor

Compilador de C-Simplificado em C11. Analisa o codigo-fonte, gera LLVM IR,
otimiza com `opt -O2` e gera um executavel nativo com Clang.

## Linux

Requisitos: GCC ou Clang com C11, GNU Make, Python 3.9+, LLVM `opt` e Clang
15 ou superior (mesma versao principal), linker e biblioteca C nativos.

```sh
make
./dor programa.csim
```

Para disponibilizar o comando globalmente:

```sh
make install
export PATH="$HOME/.local/bin:$PATH"
dor programa.csim
```

O `make install` instala em `~/.local` por padrao; use `PREFIX` para alterar.
O diretorio bin deve estar no PATH. O executavel gerado e nativo da plataforma;
no Linux, a extensao .exe e apenas uma convencao de nome (formato ELF).

## Uso

| Comando | Resultado |
| --- | --- |
| `dor programa.csim` | `exe/programa.exe` |
| `dor programa.csim --emit-llvm` | Executavel e LLVM IR otimizado (.ll) |
| `dor programa.csim --debug` | Executavel, IR original, IR otimizado e log de tokens, tabela e analises |
| `dor programa.csim -o pasta` | Altera o diretorio de saida |

Tambem aceita a extensao .ccim. Execute o resultado com
`./exe/programa.exe`. A pasta de saida e relativa ao diretorio atual.
Os intermediarios ficam em uma pasta temporaria removida automaticamente.
Erros interrompem a compilacao com codigo de saida diferente de zero.
Uma falha do frontend, otimizador ou linker preserva resultados anteriores.

As variaveis de ambiente `OPT` e `CLANG` selecionam as ferramentas LLVM.
`make clean` remove apenas o build do compilador.

A versao completa de desenvolvimento, incluindo testes e geradores de
codigo, esta na branch `final/overkill`. O suporte Windows desta interface
ainda nao foi validado.
