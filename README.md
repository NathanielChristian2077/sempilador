# sempilador (dor)

Compilador de C-Simplificado implementado em C11. O comando `dor` realiza
análise léxica, sintática e semântica, geração de LLVM IR, otimização
(`opt -O2`) e geração de um executável nativo com Clang.

## Linux

### Requisitos

- GCC ou Clang com suporte a C11;
- GNU Make e Python 3.9 ou superior;
- LLVM (`opt`) e Clang 15 ou superior, preferencialmente da mesma versão principal;
- Linker e biblioteca C nativos.

As ferramentas devem estar disponíveis no `PATH`. O lexer e as tabelas
LL(1) já estão versionados; não é necessário instalar re2c nem regenerar o parser.

### Instalação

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

## Windows

Para preparar a toolchain nativa, instale o [MSYS2](https://www.msys2.org/)
e execute os comandos no terminal **MSYS2 CLANG64**.

```sh
pacman -Syu
pacman -S --needed mingw-w64-clang-x86_64-{clang,llvm,make,python}
```

Se a atualização pedir para fechar o terminal, reabra o mesmo ambiente e execute
`pacman -Syu` novamente antes de instalar os pacotes.

No Windows ARM64, use o terminal **MSYS2 CLANGARM64**, substitua o prefixo
dos pacotes por `mingw-w64-clang-aarch64-` e use `clangarm64\bin` no `Path`.

Execute estes comandos no PowerShell, na raiz do repositório. Ajuste
`C:\msys64` se o MSYS2 estiver em outro local.

```powershell
$env:Path = "C:\msys64\clang64\bin;$env:Path"
mingw32-make install
$env:Path = "$env:USERPROFILE\.local\bin;$env:Path"

dor programa.csim
.\exe\programa.exe
```

A instalação padrão usa `%USERPROFILE%\.local`. Para usar `dor` em novas
sessões do PowerShell ou do CMD, adicione os dois diretórios acima ao
`Path` de usuário do Windows. Para usar diretamente da raiz do repositório,
execute `mingw32-make` e chame `.\dor.cmd programa.csim`.

## Uso

Crie um arquivo `programa.csim`:

```c
main() {
    println("Ola, mundo!");
}
```

No Linux, compile o arquivo e execute o binário gerado.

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

O executável tem formato ELF no Linux e PE no Windows. A extensão `.exe`
é usada nos dois sistemas.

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
├── dor.cmd    # Atalho para o comando no Windows
├── Makefile   # Build e instalação
├── README.md
└── LICENSE
```

A branch `main` contém a versão de distribuição. A branch
[`final/overkill`](https://github.com/NathanielChristian2077/sempilador/tree/final/overkill)
preserva a versão completa de desenvolvimento, incluindo testes, benchmarks,
geradores e documentação técnica.
