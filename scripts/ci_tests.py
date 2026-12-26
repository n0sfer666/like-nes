#!/usr/bin/env python3
import argparse
import os
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from ci_tests_run import execute, expand, read_targets, tail  # noqa: E402
from ci_tests_table import CASES, EXTRA, OPTIONAL, SERIAL, SKIP, SYNTHETIC, Case  # noqa: E402
import py_utf8  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
SLOWEST = 5


def select(executables):
    return sorted(name for name in executables if name.endswith("_test") or name in EXTRA)


def table_problems(executables, required=()):
    named = {*CASES, *EXTRA, *SERIAL, *SKIP, *required} - (set(OPTIONAL) - set(required))
    return [f"{name}: ожидается раннером, но не собрана" for name in sorted(named - set(executables))]


def skipped(executables):
    absent = {name: reason for name, reason in OPTIONAL.items() if name not in executables}
    return {**SKIP, **absent}


def plan(targets, synthetic, scratch):
    for name in select(targets.executables):
        if name in SKIP:
            continue
        cases = CASES.get(name, (Case(),))
        for number, case in enumerate(cases, 1):
            label = name if len(cases) == 1 else f"{name}#{number}"
            room = scratch / label.replace("#", "-")
            room.mkdir()
            arguments = [expand(argument, targets, synthetic, room) for argument in case.args]
            yield name, label, [str(targets.executables[name]), *arguments], case


def run_all(jobs, workers, timeout):
    def start(job):
        _, label, command, case = job
        result = execute(label, command, case, timeout, ROOT)
        print(f"  {'FAIL' if result.problem else 'ok  '} {label} ({result.seconds:.1f} с)", flush=True)
        return result

    together = [job for job in jobs if job[0] not in SERIAL]
    alone = [job for job in jobs if job[0] in SERIAL]
    with ThreadPoolExecutor(workers) as pool:
        results = list(pool.map(start, together))
    return results + [start(job) for job in alone]


def report(results, problems, skips=SKIP):
    for name, reason in sorted(skips.items()):
        print(f"  SKIP {name} — {reason}")
    slowest = sorted(results, key=lambda result: result.seconds, reverse=True)[:SLOWEST]
    print("самые долгие: " + ", ".join(f"{result.label} {result.seconds:.1f} с" for result in slowest))
    failed = [result for result in results if result.problem]
    for result in failed:
        print(f"FAIL {result.label}: {result.problem}\n{tail(result.output)}")
    for problem in problems:
        print(f"FAIL {problem}")
    if not results:
        print("FAIL ни одного теста не найдено")
    bad = len(failed) + len(problems) + (not results)
    print(f"ci-tests: {'FAIL' if bad else 'PASS'} — запусков {len(results)}, провалов {bad}, пропущено {len(skips)}")
    return 1 if bad else 0


def main():
    py_utf8.enable()
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", type=Path, default=ROOT / "build")
    parser.add_argument("--timeout", type=int, default=120)
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    parser.add_argument("--require", default="", help="цели через запятую, без которых сборка не годится")
    parser.add_argument("--selftest", action="store_true")
    options = parser.parse_args()
    if options.selftest:
        from ci_tests_selftest import selftest
        return selftest()
    targets = read_targets(options.build.resolve())
    skips = skipped(targets.executables)
    problems = table_problems(targets.executables, tuple(filter(None, options.require.split(","))))
    if problems:
        return report([], problems, skips)
    idle = sorted(set(targets.executables) - set(select(targets.executables)))
    print("собраны, но сами не запускаются: " + ", ".join(idle))
    with tempfile.TemporaryDirectory(prefix="ci-tests-", ignore_cleanup_errors=True) as temp:
        scratch = Path(temp).resolve()
        synthetic = scratch / "synthetic.bundle"
        baker = [str(targets.executables["assetc"]), "--synthetic", str(synthetic)]
        baked = execute("assetc --synthetic", baker, SYNTHETIC, options.timeout, ROOT)
        if baked.problem:
            return report([baked], [], skips)
        jobs = list(plan(targets, synthetic, scratch))
        return report([baked, *run_all(jobs, options.jobs, options.timeout)], [], skips)


if __name__ == "__main__":
    sys.exit(main())
