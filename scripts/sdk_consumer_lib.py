"""Shared steps of the gates that build a project against a freshly installed SDK."""

import os
from pathlib import Path
import platform
import subprocess
import sys


ROOT = Path(__file__).resolve().parent.parent
SDK_CONFIG = Path("lib/cmake/like-nes")
EXE = ".exe" if os.name == "nt" else ""
SYSTEM = {"Darwin": "macos", "Linux": "linux", "Windows": "windows"}


def run(*cmd, cwd=ROOT):
    args = list(map(str, cmd))
    print("+", subprocess.list2cmdline(args), flush=True)
    subprocess.run(args, cwd=cwd, check=True)


def capture(*cmd, accepted=0, cwd=ROOT, timeout=30):
    code, output = attempt(*cmd, cwd=cwd, timeout=timeout)
    if code != accepted:
        raise RuntimeError(output)
    return output


def attempt(*cmd, cwd=ROOT, timeout=30):
    result = subprocess.run(
        list(map(str, cmd)), cwd=cwd, text=True, encoding="utf-8", errors="replace",
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout,
    )
    return result.returncode, result.stdout


def install(build, prefix, component):
    run("cmake", "--install", build, "--config", "Release", "--prefix", prefix, "--component", component)


def configure(source, prefix, output):
    return ("cmake", "-S", source, "-B", output, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
            f"-Dlike-nes_DIR={(prefix / SDK_CONFIG).as_posix()}")


def check_inventory(prefix, *components):
    command = [sys.executable, ROOT / "scripts" / "check_sdk_composition.py", "--prefix", prefix,
               "--platform", SYSTEM[platform.system()]]
    for component in components:
        command += ["--component", component]
    archives = prefix / "lib/like-nes"
    if (archives / ("audio_device.lib" if os.name == "nt" else "libaudio_device.a")).is_file():
        command.append("--audio-device")
    run(*command)
