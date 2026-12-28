#!/usr/bin/env python3
"""Check the declared SDK exports or compare a fresh install with that inventory."""
import argparse
import re
from pathlib import Path

from sdk_header_names import TOKEN, names_in

ROOT = Path(__file__).resolve().parent.parent
CONFIG = "lib/cmake/like-nes"
LIB = "lib/like-nes"
INC = "include/like-nes"
SHARE = "share/like-nes"
TARGET = re.compile(r"[a-z0-9_]+")
PLATFORMS = ("macos", "linux", "windows", "ios-sim", "ios-device", "android-arm64-v8a", "android-x86_64")
COMPONENTS = ("local_lobby", "net_lobby")


def declared(text, suffix, pattern=TARGET):
    values, error = names_in(text, "LIKE_NES_SDK_" + suffix, pattern)
    if error or len(values) != len(set(values)):
        raise ValueError(error or f"{suffix}: duplicate entries")
    return values


def header_destination(path):
    return Path(path).as_posix().split("/", 1)[1]


def inventory(root, platform, debug, audio, components):
    text = (root / "cmake/sdk_headers.cmake").read_text(encoding="utf-8")
    base = ["engine/" + h for h in declared(text, "HEADERS", TOKEN)]
    static = declared(text, "STATIC")
    interface = declared(text, "INTERFACE")
    engine = declared(text, "ENGINE")
    optional = declared(text, "COMPONENTS")
    if set(optional) != set(COMPONENTS) or set(optional) & set(static + interface):
        raise ValueError("base targets overlap with independent Lobby components")
    if not set(engine) <= set(static + interface):
        raise ValueError("the engine target links an undeclared base target")
    if not audio:
        base.remove("engine/audio/device.hpp")
    else:
        static += declared(text, "AUDIO_STATIC")
    desktop = platform in ("macos", "linux", "windows")
    android = platform.startswith("android-")
    base += declared(text, ("DESKTOP" if desktop else "MOBILE") + "_HEADERS", TOKEN)
    static += declared(text, ("DESKTOP" if desktop else "MOBILE") + "_STATIC")
    if android:
        static += declared(text, "ANDROID_STATIC")
    for component in optional:
        paths = declared(text, component + "_HEADERS", TOKEN)
        check_sources(root, paths)
        if component in components:
            static.append(component)
    for component in optional:
        if static.count(component) != (component in components):
            raise ValueError(f"{component}: archive listed outside its component")
    if len(set(static + interface)) != len(static + interface):
        raise ValueError("repeated SDK target")
    check_sources(root, base)
    extra = ["webgpu/webgpu.h", "webgpu/wgpu.h"]
    if desktop:
        extra += ["GLFW/glfw3.h", "GLFW/glfw3native.h", "glfw3webgpu.h"]
    headers = {f"{INC}/{header_destination(h)}" for h in base}
    headers |= {f"{INC}/third_party/{h}" for h in extra}
    for component in components:
        headers |= {f"{INC}/components/{component}/{Path(h).name}"
                    for h in declared(text, component + "_HEADERS", TOKEN)}
    files = headers | common_files(static, platform, debug)
    files |= platform_files(root, platform)
    return files, static, interface, engine


def check_sources(root, sources):
    for item in sources:
        parts = item.split("/")
        path = root / item
        if len(parts) < 2 or parts[0] not in {"engine", "platform", "tools"} or set(parts) & {"", ".", ".."}:
            raise ValueError(f"{item}: invalid SDK source path")
        if not path.is_file() or path.resolve() != path:
            raise ValueError(f"{item}: missing or aliased SDK source header")
    names = [Path(h).name.casefold() for h in sources]
    if len(set(names)) != len(names):
        raise ValueError("SDK headers in a component need distinct basenames")


def common_files(static, platform, debug):
    archives = [f"{t}.lib" if platform == "windows" else f"lib{t}.a" for t in static]
    files = {f"{LIB}/{name}" for name in archives}
    if debug:
        files |= {f"{LIB}/debug/{name}" for name in archives}
    files.add(f"{SHARE}/library.bundle")
    files |= {f"{CONFIG}/{name}" for name in ("like-nesConfig.cmake", "like-nesConfigVersion.cmake",
                                             "like_nes_bake.cmake", "like_nes_bake_materials.cmake",
                                             "like_nes_bake_place.cmake", "sdk_platform.cmake")}
    return files


def platform_files(root, platform):
    runtimes = {"macos": "bin/libwgpu_native.dylib", "linux": "bin/libwgpu_native.so",
                "windows": "bin/wgpu_native.dll"}
    if platform in runtimes:
        files = {runtimes[platform], f"{CONFIG}/sdk_config_desktop.cmake"}
        files.add("bin/assetc.exe" if platform == "windows" else "bin/assetc")
        if platform == "windows":
            files.add(f"{LIB}/wgpu_native.dll.lib")
        return files
    files = {f"{LIB}/libwgpu_native.a"}
    files |= {f"{CONFIG}/{name}" for name in ("sdk_config_mobile.cmake", "sdk_host.cmake", "like_nes_mobile_app.cmake")}
    licenses = (root / "cmake/licenses.manifest").read_text(encoding="utf-8").splitlines()
    files |= {f"{SHARE}/licenses/{Path(name).name}" for name in licenses}
    if platform.startswith("android-"):
        files |= {f"{SHARE}/platform/android/{name}" for name in
                  ("AndroidManifest.xml.in", "DiscoveryBridge.java", "android_sdk.sh", "package_apk.sh",
                   "res/values/styles.xml")}
    else:
        files.add(f"{SHARE}/platform/ios/Info.plist.in")
    return files


def check_install(prefix, platform, expected, static, interface, engine, components):
    present = {p.relative_to(prefix).as_posix() for p in prefix.rglob("*") if p.is_file() or p.is_symlink()}
    problems = [f"missing {p}" for p in sorted(expected - present)]
    problems += [f"unexpected {p}" for p in sorted(present - expected)]
    if problems:
        raise ValueError("\n".join(problems))
    config = (prefix / CONFIG / "like-nesConfig.cmake").read_text(encoding="utf-8")
    declared_platforms = re.findall(r'^set\(_ln_platform "([^"]*)"\)$', config, re.M)
    expected_platform = "desktop" if platform in ("macos", "linux", "windows") else platform
    if declared_platforms != [expected_platform]:
        raise ValueError(f"installed config: expected platform {expected_platform}, found {declared_platforms}")
    target_lists = (
        ("static", set(static) - set(components)),
        ("interface", interface),
        ("engine", engine),
        ("components", COMPONENTS),
    )
    for key, values in target_lists:
        matches = re.findall(r'^set\(_ln_' + key + r' "([^"]*)"\)$', config, re.M)
        if len(matches) != 1 or sorted(matches[0].split(";")) != sorted(values):
            raise ValueError(f"installed config: {key} targets differ from the inventory")
    for component in COMPONENTS:
        for line in config.splitlines():
            if line.startswith("set(_ln_links_") and not line.startswith(f"set(_ln_links_{component} ") \
                    and f"like-nes::{component}" in line:
                raise ValueError(f"installed config: unexpected dependency on {component} in {line}")
    return len(present)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", type=Path)
    parser.add_argument("--platform", choices=PLATFORMS)
    parser.add_argument("--debug", action="store_true")
    parser.add_argument("--audio-device", action="store_true")
    parser.add_argument("--component", action="append", choices=COMPONENTS, default=[])
    args = parser.parse_args()
    if bool(args.prefix) != bool(args.platform):
        parser.error("--prefix and --platform are used together")
    try:
        if args.prefix:
            parts = inventory(ROOT, args.platform, args.debug, args.audio_device, args.component)
            count = check_install(args.prefix, args.platform, *parts, args.component)
            print(f"sdk-composition: PASS - {count} installed files ({args.platform})")
        else:
            for platform in PLATFORMS:
                inventory(ROOT, platform, True, True, COMPONENTS)
                inventory(ROOT, platform, False, False, ())
            print("sdk-composition: PASS - source export inventory")
    except (OSError, ValueError) as error:
        parser.exit(1, f"sdk-composition: FAIL - {error}\n")


if __name__ == "__main__":
    main()
