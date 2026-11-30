#!/usr/bin/env python3
"""Compile a C-Simplificado source to an optimized native executable."""

import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--opt", default="opt")
    parser.add_argument("--clang", default="clang")
    parser.add_argument("--exeext", default="")
    args = parser.parse_args()

    name = args.source.stem
    destination = args.directory / "native" / name
    try:
        destination.parent.mkdir(parents=True, exist_ok=True)
        # Stage the outputs together so a failed compiler, optimizer or linker
        # cannot replace the artifacts from an earlier successful run.
        with TemporaryDirectory(prefix=f".{name}-", dir=destination.parent) as staging:
            workspace = Path(staging)
            original = workspace / f"{name}.ll"
            optimized = workspace / f"{name}.opt.ll"
            executable = workspace / f"{name}{args.exeext}"

            subprocess.run([args.compiler.resolve(), args.source, original], check=True)
            target = subprocess.check_output([args.clang, "-dumpmachine"], text=True).strip()
            subprocess.run([args.opt, "-S", "-O2", f"-mtriple={target}", original,
                            "-o", optimized], check=True)
            # The backend can lower floating-point remainder to fmod in libm.
            subprocess.run([args.clang, optimized, "-lm", "-o", executable], check=True)

            destination.mkdir(exist_ok=True)
            for artifact in (original, optimized, executable):
                artifact.replace(destination / artifact.name)
    except subprocess.CalledProcessError as error:
        parser.exit(1, f"{Path(error.cmd[0]).name} falhou (codigo {error.returncode}).\n")
    except OSError as error:
        parser.exit(1, f"Falha na compilacao nativa: {error}\n")

    print(f"LLVM IR: {destination / original.name}")
    print(f"LLVM IR otimizado: {destination / optimized.name}")
    print(f"Executavel: {destination / executable.name}")


if __name__ == "__main__":
    main()
