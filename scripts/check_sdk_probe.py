#!/usr/bin/env python3
"""Build tests/sdk_probe against a freshly installed SDK and check its bake, hashes and live tuning."""

import argparse
from pathlib import Path
import platform
import re
import shutil
import sys
import tempfile

from sdk_consumer_lib import EXE, ROOT, SYSTEM, capture, check_inventory, configure, install, run

PROBE = ROOT / "tests" / "sdk_probe"
sys.path.insert(0, str(PROBE))

import live_tuning  # noqa: E402

HASH = re.compile(r"^probe state hash = (0x[0-9a-f]{16})$", re.MULTILINE)


def check_component(build, prefix, work):
    install(build, prefix, "sdk")
    refusal = capture(*configure(PROBE, prefix, work / "no-lobby"), accepted=1)
    if "local_lobby" not in refusal:
        raise RuntimeError(f"the refusal does not name local_lobby:\n{refusal}")
    install(build, prefix, "local_lobby")
    check_inventory(prefix, "local_lobby")


def check_bake(baker, prepared, work):
    again = work / "again.bundle"
    run(baker, "--manifest", PROBE / "probe.manifest", again, "--strict")
    if again.read_bytes() != prepared.read_bytes():
        raise RuntimeError("repeated bakes differ")


def check_golden(probe):
    rows = [line.split() for line in (PROBE / "golden.txt").read_text(encoding="utf-8").splitlines()]
    if len(rows) < 2:
        raise RuntimeError("golden.txt needs a short and a long run")
    wrong = []
    for ticks, expected in rows:
        first = capture(probe, ticks)
        if capture(probe, ticks) != first:
            raise RuntimeError(f"two runs of {ticks} ticks differ")
        print(first, end="")
        found = HASH.search(first)
        if found is None or found[1] != expected:
            wrong.append(f"{ticks} ticks: expected {expected}")
    if wrong:
        raise RuntimeError("; ".join(wrong))


def portable_copy(out, prefix, work):
    runtime = [item.name for item in (prefix / "bin").iterdir() if "wgpu" in item.name]
    if not runtime:
        raise RuntimeError("the prefix has no wgpu runtime")
    portable = work / "portable"
    portable.mkdir()
    for name in (f"sdk_probe{EXE}", "probe.bundle", "library.bundle", *sorted(runtime)):
        shutil.copy2(out / name, portable / name)
    if (portable / "library.bundle").read_bytes() != (prefix / "share/like-nes/library.bundle").read_bytes():
        raise RuntimeError("library.bundle differs from the installed one")
    prefix.rename(work / "sdk-hidden")
    out.rename(work / "build-hidden")
    return portable / f"sdk_probe{EXE}"


def check(build, work):
    prefix, out = work / "sdk", work / "probe"
    check_component(build, prefix, work)
    run(*configure(PROBE, prefix, out))
    run("cmake", "--build", out, "--config", "Release")
    run("ctest", "--test-dir", out, "--output-on-failure", "--no-tests=error", "-C", "Release")
    check_bake(out / f"probe_assetc{EXE}", out / "probe.bundle", work)
    probe = portable_copy(out, prefix, work)
    check_golden(probe)
    live_tuning.check(probe, PROBE / "tuning", capture)
    print(f"sdk-probe: PASS ({SYSTEM[platform.system()]})")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--engine-build", type=Path, required=True)
    parser.add_argument("--work-parent", type=Path)
    args = parser.parse_args()
    build = args.engine_build.resolve()
    run("cmake", "--build", build, "--config", "Release", "--target", "like_nes_sdk", "local_lobby", "--parallel", "4")
    with tempfile.TemporaryDirectory(prefix="sdk-probe-", dir=args.work_parent) as temp:
        check(build, Path(temp))


if __name__ == "__main__":
    main()
