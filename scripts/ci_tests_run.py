import os
import re
import subprocess
import tempfile
import time
from pathlib import Path
from typing import NamedTuple

EXECUTABLE = re.compile(r"^(.+): \w+_EXECUTABLE_LINKER__")
MODULE = re.compile(r"^(.+): \w+_(?:MODULE|SHARED)_LIBRARY_LINKER__")
TOKEN = re.compile(r"\{(mod|exe):([a-z0-9_]+)\}")
TAIL_LINES = 40


class Targets(NamedTuple):
    executables: dict
    modules: dict


class Result(NamedTuple):
    label: str
    seconds: float
    problem: str
    output: str


def parse_targets(listing, build):
    executables, modules = {}, {}
    for line in listing.splitlines():
        for pattern, found in ((EXECUTABLE, executables), (MODULE, modules)):
            hit = pattern.match(line)
            if hit:
                relative = hit[1].replace("\\", "/")
                found[Path(relative).stem] = build / relative
    return Targets(executables, modules)


def read_targets(build):
    listing = subprocess.run(
        ["ninja", "-C", str(build), "-t", "targets", "all"],
        check=True, stdout=subprocess.PIPE, encoding="utf-8", errors="replace",
    ).stdout
    return parse_targets(listing, build)


def expand(argument, targets, synthetic, scratch):
    tables = {"mod": targets.modules, "exe": targets.executables}
    argument = argument.replace("{synthetic}", str(synthetic)).replace("{tmp}", str(scratch))
    return TOKEN.sub(lambda hit: str(tables[hit[1]][hit[2]]), argument)


def judge(code, output, want):
    if code != 0:
        return f"код возврата {code}"
    missing = [text for text in want if text not in output]
    return f"в выводе нет «{missing[0]}»" if missing else ""


def execute(label, command, case, timeout, cwd):
    started = time.monotonic()
    with tempfile.TemporaryFile() as log:
        try:
            code = subprocess.run(
                command, cwd=cwd, env={**os.environ, **dict(case.env)}, timeout=timeout,
                stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
            ).returncode
            problem = ""
        except subprocess.TimeoutExpired:
            code, problem = None, f"не завершился за {timeout} с"
        except OSError as error:
            code, problem = None, f"не запустился: {error}"
        log.seek(0)
        output = log.read().decode("utf-8", errors="replace")
    if code is not None:
        problem = judge(code, output, case.want)
    return Result(label, time.monotonic() - started, problem, output)


def tail(output):
    return "\n".join(f"    {line}" for line in output.splitlines()[-TAIL_LINES:])
