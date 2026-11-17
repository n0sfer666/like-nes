#!/usr/bin/env python3
"""Install the freshly built SDK, build Pilot as a consumer, and exercise both modes."""

import argparse
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parent.parent
PILOT = ROOT / "games" / "pilot"
SDK_CONFIG = Path("lib/cmake/like-nes")
EXE = ".exe" if os.name == "nt" else ""


def run(*cmd, cwd=ROOT):
    args = list(map(str, cmd))
    print("+", subprocess.list2cmdline(args), flush=True)
    subprocess.run(args, cwd=cwd, check=True)


def capture(*cmd, accepted=0, cwd=ROOT):
    result = subprocess.run(
        list(map(str, cmd)), cwd=cwd, text=True, encoding="utf-8", errors="replace",
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30,
    )
    if result.returncode != accepted:
        raise RuntimeError(result.stdout)
    return result.stdout


def install(build, prefix, component):
    run("cmake", "--install", build, "--config", "Release", "--prefix", prefix, "--component", component)


def configure(prefix, output):
    return ("cmake", "-S", PILOT, "-B", output, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
            f"-Dlike-nes_DIR={(prefix / SDK_CONFIG).as_posix()}")


def compare_bundles(baker, prepared, work):
    out = work / "rebake.bundle"
    run(baker, "--manifest", PILOT / "pilot.manifest", out, "--strict")
    if out.read_bytes() != prepared.read_bytes():
        raise RuntimeError("repeated Pilot bakes differ")


def verify_golden(game):
    seen = set()
    for line in (PILOT / "golden.txt").read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        case, frames, expected = line.split()
        if case in seen or case not in ("road", "grab") or int(frames) <= 0:
            raise RuntimeError(f"invalid golden row: {line}")
        seen.add(case)
        flags = ["--scenario", case] if case == "grab" else []
        arguments = ("--headless", "--bot", "--frames", frames, *flags)
        first = capture(game, *arguments)
        if first != capture(game, *arguments):
            raise RuntimeError(f"repeated {case} differs")
        match = re.search(r"^pilot fight hash = (0x[0-9a-f]{16})$", first, re.MULTILINE)
        if match is None or match[1] != expected:
            raise RuntimeError(f"expected {line}\n{first}")
        print(f"{case}: {first}", end="")
    if seen != {"road", "grab"}:
        raise RuntimeError("road and grab goldens are required")


def check(build, work):
    prefix = work / "sdk"
    install(build, prefix, "sdk")
    rejected = capture(*configure(prefix, work / "missing-lobby"), accepted=1)
    if "local_lobby" not in rejected:
        raise RuntimeError(f"incomplete prefix did not name local_lobby:\n{rejected}")
    install(build, prefix, "local_lobby")

    system = {"Darwin": "macos", "Linux": "linux", "Windows": "windows"}[platform.system()]
    inventory = [sys.executable, ROOT / "scripts" / "check_sdk_composition.py", "--prefix", prefix,
                 "--platform", system, "--component", "local_lobby"]
    archives = prefix / "lib/like-nes"
    if (archives / ("audio_device.lib" if os.name == "nt" else "libaudio_device.a")).is_file():
        inventory.append("--audio-device")
    run(*inventory)

    out = work / "pilot"
    run(*configure(prefix, out))
    run("cmake", "--build", out, "--config", "Release")
    run("ctest", "--test-dir", out, "--output-on-failure", "-C", "Release")
    compare_bundles(out / f"pilot_assetc{EXE}", out / "pilot.bundle", work)

    portable = work / "portable"
    portable.mkdir()
    names = {item.name for item in (prefix / "bin").iterdir() if "wgpu" in item.name}
    if not names:
        raise RuntimeError("could not identify the installed runtime")
    for name in (f"game_pilot{EXE}", "pilot.bundle", "library.bundle", *sorted(names)):
        shutil.copy2(out / name, portable / name)
    if (portable / "library.bundle").read_bytes() != (prefix / "share/like-nes/library.bundle").read_bytes():
        raise RuntimeError("SDK library.bundle changed")
    prefix.rename(work / "sdk-hidden")
    game = portable / f"game_pilot{EXE}"
    verify_golden(game)
    run(sys.executable, PILOT / "tests/live_tuning.py", "--game", game, "--source", PILOT / "tuning")
    print(f"Pilot installed SDK: PASS ({system})")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--engine-build", type=Path, required=True)
    parser.add_argument("--work-parent", type=Path)
    args = parser.parse_args()
    build = args.engine_build.resolve()
    run("cmake", "--build", build, "--config", "Release", "--target", "like_nes_sdk", "local_lobby", "--parallel", "4")
    with tempfile.TemporaryDirectory(prefix="pilot-sdk-", dir=args.work_parent) as temp:
        check(build, Path(temp))


if __name__ == "__main__":
    main()
