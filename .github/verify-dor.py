import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory

args = argparse.ArgumentParser()
args.add_argument('repository', type=Path)
args.add_argument('fixtures', type=Path)
args = args.parse_args()
repo, fixtures = args.repository.resolve(), args.fixtures.resolve()
windows = os.name == 'nt'
make = ['mingw32-make' if windows else 'make']
environment = os.environ.copy()

def run(command, *, expected=0, cwd=repo, env=environment, stdin=b''):
    result = subprocess.run(command, cwd=cwd, env=env, input=stdin,
                            capture_output=True, timeout=90)
    assert result.returncode == expected, (command, result.returncode, result.stdout, result.stderr)
    return result


def verify_format(path):
    raw = path.read_bytes()
    if windows:
        assert raw[:2] == b'MZ', path
        offset = struct.unpack_from('<I', raw, 0x3c)[0]
        assert raw[offset:offset+4] == b'PE\0\0', path
        machine = struct.unpack_from('<H', raw, offset + 4)[0]
        assert machine in (0x8664, 0xaa64), (machine, path)
    else:
        assert raw[:4] == b'\x7fELF', path


def verify_fixture(source, path):
    expected = source.with_suffix('.out').read_bytes().replace(b'\r\n', b'\n')
    input_path = source.with_suffix('.in')
    received = run([path], stdin=input_path.read_bytes() if input_path.exists() else b'').stdout
    assert received.replace(b'\r\n', b'\n') == expected, (source, received, expected)


with TemporaryDirectory(prefix='dor QA ') as tmp:
    workspace = Path(tmp)
    prefix = workspace / 'custom prefix'
    run([*make, 'clean'])
    run([*make, 'install', f'PREFIX={prefix.as_posix()}',
         'CFLAGS=-std=c11 -O2 -Wall -Wextra -Wpedantic -Werror'])
    environment['PATH'] = str(prefix / 'bin') + os.pathsep + environment['PATH']
    installed = ['cmd.exe', '/d', '/c', 'dor'] if windows else ['dor']
    local = ['cmd.exe', '/d', '/c', 'dor.cmd'] if windows else ['./dor']
    assert b'--emit-llvm' in run([*installed, '--help'], cwd=workspace).stdout
    assert b'--debug' in run([*local, '--help']).stdout
    source_dir = workspace / 'fontes ç 漢'
    source_dir.mkdir()
    output = workspace / 'saida ü 漢 com espaços'
    found = sorted((fixtures / 'codegen').glob('*.csim'))
    assert len(found) == 9, found
    for source in found:
        target = source_dir / f'{source.stem} ç 漢.ccim'
        target.write_bytes(source.read_bytes())
        result = run([*installed, target, '-o', output], cwd=workspace)
        assert not result.stderr and len(result.stdout.splitlines()) == 1, result
        executable = output / target.with_suffix('.exe').name
        reported = Path(result.stdout.decode("utf-8").strip())
        assert reported.name == executable.name and reported.samefile(executable), (reported, executable)
        verify_format(executable)
        verify_fixture(source, executable)
    assert set(p.suffix for p in output.iterdir()) == {'.exe'}
    assert len(list(output.iterdir())) == 9
    print('9 programs compiled and ran with expected output', flush=True)

    source = source_dir / 'modos.csim'
    fixture = fixtures / 'codegen' / 'arrays.csim'
    shutil.copyfile(fixture, source)
    default_output = workspace / 'exe'
    executable = default_output / 'modos.exe'
    run([*installed, source, '--emit-llvm'], cwd=workspace)
    assert {p.name for p in default_output.iterdir()} == {'modos.exe', 'modos.ll'}
    optimized = (default_output / 'modos.ll').read_bytes()
    assert b'target triple' in optimized and (b'windows' in optimized) == windows
    verify_fixture(fixture, executable)
    baseline = executable.read_bytes()
    run([*installed, source, '--debug'], cwd=workspace)
    assert {p.name for p in default_output.iterdir()} == {
        'modos.exe', 'modos.ll', 'modos.raw.ll', 'modos.log'
    }
    raw = (default_output / 'modos.raw.ll').read_bytes()
    assert optimized.count(b' alloca ') < raw.count(b' alloca ')
    assert b'Analise semantica' in (default_output / 'modos.log').read_bytes()
    pristine = {p.name: p.read_bytes() for p in default_output.iterdir()}
    for bad, diagnostic, flags in [
        ('invalid_number.csim', b'erro lexico', []),
        ('semantic_error.csim', b'Analise semantica', ['--debug']),
    ]:
        shutil.copyfile(fixtures / bad, source)
        result = run([*installed, source, *flags], expected=1, cwd=workspace)
        assert diagnostic in result.stderr, result
        assert pristine == {p.name: p.read_bytes() for p in default_output.iterdir()}
    source.write_text('main() { println("falta ponto e virgula") }\n', encoding='utf-8')
    result = run([*installed, source], expected=1, cwd=workspace)
    assert b'esperado' in result.stderr, result
    assert pristine == {p.name: p.read_bytes() for p in default_output.iterdir()}
    shutil.copyfile(fixture, source)
    for tool in ('OPT', 'CLANG'):
        env = {**environment, tool: str(workspace / f'no {tool} here')}
        run([*installed, source, '--debug'], expected=1, cwd=workspace, env=env)
        assert pristine == {p.name: p.read_bytes() for p in default_output.iterdir()}
    run([*make, 'clean'])
    run([*make, 'clean'])
    assert not (repo / 'src' / 'bin').exists()
    run([*installed, source], cwd=workspace)
    verify_fixture(fixture, executable)
    assert baseline[:2] == executable.read_bytes()[:2]
    print('Local and installed CLI, three output modes, Unicode paths, diagnostics, output preservation and clean verified', flush=True)
