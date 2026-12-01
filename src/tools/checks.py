#!/usr/bin/env python3
"""Portable CLI, lexer-generation and LLVM integration checks."""
import argparse
import difflib
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def capture(command, *, input_data=b"", cwd=None):
    return subprocess.run(command, input=input_data, capture_output=True, cwd=cwd, timeout=60)


def run(command, *, expected=0, input_data=b"", log=None):
    result = capture(command, input_data=input_data)
    if log is not None:
        Path(log).write_bytes(result.stdout)
    if result.returncode != expected:
        raise RuntimeError(f"{command[0]}: exit {result.returncode}, expected {expected}\n"
                           + result.stdout.decode("utf-8", errors="replace")
                           + result.stderr.decode("utf-8", errors="replace"))
    return result.stdout


def cli(args):
    compiler = str(Path(args.compiler).resolve())
    directory = Path(args.directory)
    directory.mkdir(parents=True, exist_ok=True)
    cases = [
        ("valid", "valid", 0, [b"programa valido", b"LLVM gerado em"]),
        ("semantic_error", "semantic_error", 1, [b"Linha 4, coluna 5: tipos incompat"]),
        ("symbol", "build_error", 1, [b"Linha 4, coluna 1: esperado", b"contador"]),
        ("invalid_number", "invalid_number", 1,
         [b"Linha 1, coluna 12: erro lexico", b'encontrado token invalido "2D"']),
    ]
    for source, name, status, fragments in cases:
        ir = directory / f"{source}.ll"
        ir.unlink(missing_ok=True)
        output = run([compiler, f"test/{source}.csim", str(ir)], expected=status,
                     log=directory / f"test_{name}.out")
        if any(fragment not in output for fragment in fragments):
            raise RuntimeError(f"CLI: missing diagnostic for {source}")
        if ir.exists() != (status == 0):
            raise RuntimeError(f"CLI: unexpected IR state for {source}")
    print("CLI: valid program and negative diagnostics OK")


def codegen_sources():
    sources = sorted(Path("test/codegen").glob("*.csim"))
    if not sources:
        raise RuntimeError("codegen: no test programs found")
    return sources


def check_program_output(source, command, suite, *, log=None):
    input_file = source.with_suffix(".in")
    output = run(command, input_data=input_file.read_bytes() if input_file.exists() else b"",
                 log=log)
    expected = source.with_suffix(".out").read_bytes()
    if output.replace(b"\r\n", b"\n") != expected.replace(b"\r\n", b"\n"):
        raise RuntimeError(f"{suite}: output differs for {source.stem}")
    print(f"{suite}: {source.stem} OK")


def codegen(args):
    compiler = str(Path(args.compiler).resolve())
    directory = Path(args.directory) / "codegen"
    directory.mkdir(parents=True, exist_ok=True)
    for source in codegen_sources():
        target = directory / source.stem
        ir = target.with_suffix(".ll")
        run([compiler, str(source), str(ir)], log=target.with_suffix(".log"))
        run([args.opt, "-passes=verify", "-disable-output", str(ir)])
        check_program_output(source, [args.lli, str(ir)], "codegen",
                             log=target.with_suffix(".out"))


def native_command(args, compiler, directory):
    return [sys.executable, "-B", "tools/compile_native.py", "--compiler", compiler,
            "--directory", directory, "--opt", args.opt, "--clang", args.clang,
            f"--exeext={args.exeext}"]


def native(args):
    with tempfile.TemporaryDirectory(prefix="native-check-", dir=args.directory) as work:
        command = native_command(args, args.compiler, work)
        results = Path(work) / "native"
        for source in codegen_sources():
            run([*command, "--source", str(source)])
            folder = results / source.stem
            for suffix in (".ll", ".opt.ll"):
                ir = folder / f"{source.stem}{suffix}"
                run([args.opt, "-passes=verify", "-disable-output", str(ir)])
            executable = folder / f"{source.stem}{args.exeext}"
            check_program_output(source, [str(executable.resolve())], "native")

        for name in ("invalid_number", "symbol", "semantic_error"):
            run([*command, "--source", f"test/{name}.csim"], expected=1)
            if (results / name).exists():
                raise RuntimeError(f"native: unexpected artifacts for {name}")

        # A failed optimization after successful IR emission leaves no new artifacts.
        run([*command, "--source", "test/valid.csim", "--opt", str(Path(work) / "missing-opt")],
            expected=1)
        if (results / "valid").exists():
            raise RuntimeError("native: unexpected artifacts after optimizer failure")
        print("native: rejected sources and optimizer failure OK")


def equivalence_cases():
    for source in codegen_sources():
        stdin = source.with_suffix(".in")
        yield source.stem, source.read_bytes(), stdin.read_bytes() if stdin.exists() else b"", 0
    for name, status in (("valid", 0), ("symbol", 1), ("invalid_number", 1), ("semantic_error", 1)):
        yield name, Path(f"test/{name}.csim").read_bytes(), b"", status
    extra = [
        ("main_only", b"// comment\nmain(){println(42);} // end\n", 0),
        ("forward_call", b"int f(){int x;x=func g();return x;} int g(){return 42;} "
         b"main(){int x;x=func f();println(x);}", 0),
        ("mutual_recursion",
         b"int f(int n){int x;if(n==0){return 1;}else{x=func g(n-1);return x;}} "
         b"int g(int n){int x;if(n==0){return 2;}else{x=func f(n-1);return x;}} "
         b"main(){int x;x=func f(3);println(x);}", 0),
        ("multiple_semantic_errors",
         b"int f(){int x;x=missing;return x;} int f(){return 2;} main(){int x;x=other;}", 1),
        ("late_syntax_error", b"int[0] f(){return 1;} main(){x=;}", 1),
        ("late_lexical_error", b"int[0] f(){return 1;} main(){int x;x=2D;}", 1),
        ("semantic_limit", b"int f(){int x;" + b"x=missing;" * 40 + b"return 0;} main(){}", 1),
    ]
    for name, source, status in extra:
        yield name, source, b"", status


def require_equal(label, baseline, incremental):
    if baseline == incremental:
        return
    if isinstance(baseline, bytes) and isinstance(incremental, bytes):
        diff = difflib.unified_diff(
            baseline.decode("utf-8", errors="replace").splitlines(keepends=True),
            incremental.decode("utf-8", errors="replace").splitlines(keepends=True),
            fromfile="baseline", tofile="incremental")
        label += "\n" + "".join(diff)
    else:
        label += f" (baseline={baseline!r}, incremental={incremental!r})"
    raise RuntimeError(label)


def compare_runs(label, baseline, incremental, status):
    require_equal(f"{label}: baseline exit status", status, baseline.returncode)
    require_equal(f"{label}: exit status", baseline.returncode, incremental.returncode)
    require_equal(f"{label}: stdout", baseline.stdout, incremental.stdout)
    require_equal(f"{label}: stderr", baseline.stderr, incremental.stderr)


def equivalence(args):
    reference = Path(args.baseline).resolve()
    compiler = Path(args.compiler).resolve()
    if not reference.is_file() or reference.samefile(compiler):
        raise RuntimeError("--baseline must point to a separate baseline compiler executable")
    valid = invalid = 0
    with tempfile.TemporaryDirectory(prefix="equivalence-", dir=args.directory) as work:
        for name, source, stdin, status in equivalence_cases():
            cli_runs, execution_runs, ir_outputs = [], [], []
            for variant, binary in (("baseline", reference), ("incremental", compiler)):
                directory = Path(work, name, variant).resolve()
                directory.mkdir(parents=True)
                source_file = directory / "program.csim"
                source_file.write_bytes(source)
                ir = directory / "program.ll"
                command = [binary, source_file.name, ir.name]
                result = capture(command, cwd=directory)
                require_equal(f"{name}: {variant} compiler exit status", status, result.returncode)
                cli_runs.append(result)
                if status == 0:
                    ir_outputs.append(ir.read_bytes())
                    run([args.opt, "-passes=verify", "-disable-output", ir])
                    run([*native_command(args, binary, directory), "--source", source_file])
                    artifacts = directory / "native" / "program"
                    executable = artifacts / f"program{args.exeext}"
                    execution_runs.append(capture([executable], input_data=stdin, cwd=directory))
                else:
                    if ir.exists():
                        raise RuntimeError(f"{name}: {variant} created IR for an invalid program")
                    previous = b"previous IR\n"
                    ir.write_bytes(previous)
                    repeated = capture(command, cwd=directory)
                    compare_runs(f"{name}: {variant} with existing IR", cli_runs[-1],
                                 repeated, status)
                    require_equal(f"{name}: {variant} replaced existing IR", previous,
                                  ir.read_bytes())
            compare_runs(f"{name}: compiler", *cli_runs, status)
            if status == 0:
                require_equal(f"{name}: LLVM IR", *ir_outputs)
                compare_runs(f"{name}: native executable", *execution_runs, 0)
                valid += 1
            else:
                invalid += 1
            print(f"equivalence: {name} OK")
    print(f"equivalence: {valid} native programs and {invalid} rejected inputs matched")


def lexer(args):
    output = Path(args.output)
    descriptor, temporary = tempfile.mkstemp(prefix=output.name + ".", suffix=".tmp",
                                            dir=output.parent)
    os.close(descriptor)
    temporary = Path(temporary)
    try:
        command = args.command[1:] if args.command[:1] == ["--"] else args.command
        if not command:
            raise RuntimeError("lexer: missing re2c command")
        run(command + ["-o", str(temporary), "lexer/lexer.re"])
        if args.check:
            generated = temporary.read_bytes()
            if output.read_bytes() != generated:
                difference = difflib.unified_diff(
                    output.read_text(encoding="utf-8").splitlines(True),
                    generated.decode("utf-8").splitlines(True),
                    fromfile=str(output), tofile="regenerated lexer")
                sys.stderr.writelines(difference)
                raise RuntimeError("lexer: generated file is stale; run make regen-lexer")
            print("lexer: generated file OK")
        else:
            temporary.replace(output)
    finally:
        temporary.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    for name in ("cli", "codegen", "native", "equivalence"):
        check = commands.add_parser(name)
        check.add_argument("--compiler", required=True)
        check.add_argument("--directory", required=True)
        if name in ("codegen", "native", "equivalence"):
            check.add_argument("--opt", default="opt")
        if name == "codegen":
            check.add_argument("--lli", default="lli")
        if name in ("native", "equivalence"):
            check.add_argument("--clang", default="clang")
            check.add_argument("--exeext", default="")
        if name == "equivalence":
            check.add_argument("--baseline", required=True)
    generator = commands.add_parser("lexer")
    generator.add_argument("--output", required=True)
    generator.add_argument("--check", action="store_true")
    generator.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    try:
        {"cli": cli, "codegen": codegen, "native": native,
         "equivalence": equivalence, "lexer": lexer}[args.action](args)
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
