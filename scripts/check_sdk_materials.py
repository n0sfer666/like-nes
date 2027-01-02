#!/usr/bin/env python3
"""Install the freshly built SDK, build docs/examples/sdk against it, and judge the drawn effects."""

import argparse
from pathlib import Path
import platform
import re
import shutil
import tempfile

import py_utf8
from sdk_bake_cases import check_cases
from sdk_consumer_lib import EXE, ROOT, SYSTEM, attempt, capture, check_inventory, configure, install, run


EXAMPLE = ROOT / "docs/examples/sdk"
CHECKS = ("plain sprite", "scanlines", "melt", "half of the sprite is left", "library dissolve")
SHAPES = ("circle", "merged drops", "badge", "wave", "line above the wave", "ribbon along a curve",
          "closed ribbon", "dashes along a ribbon", "stroke of a shape", "wake behind a ship", "hanging cord")
BUILD_TIMEOUT = 300


def build(out, accepted=0):
    return capture("cmake", "--build", out, accepted=accepted, timeout=BUILD_TIMEOUT)


def judge(binary, report, checks):
    code, output = attempt(binary)
    found = dict(re.findall(rf"^{report}: (.+): (\d+) wrong pixel\(s\)$", output, re.MULTILINE))
    if tuple(found) != checks or (code == 0) != (f"{report}: PASS" in output):
        raise RuntimeError(f"unexpected report, exit {code}\n{output}")
    wrong = {name for name, count in found.items() if count != "0"}
    if (code == 0) != (not wrong):
        raise RuntimeError(f"the exit code {code} contradicts the report\n{output}")
    return wrong


def wrong_pixels(out):
    return judge(out / f"materials/sdk_materials{EXE}", "sdk-materials", CHECKS)


def check_own_pass(source, out):
    if judge(out / f"shapes/sdk_shapes{EXE}", "sdk-shapes", SHAPES):
        raise RuntimeError("the shapes example draws a wrong frame")
    print("shapes, ribbons, the depth pass and a pass of the game: ok", flush=True)
    badge = source / "shapes/badge.shape"
    original = edit(badge, b"solid|ffcc00", b"solid|00ccff")
    build(out)
    if judge(out / f"shapes/sdk_shapes{EXE}", "sdk-shapes", SHAPES) != {"badge"}:
        raise RuntimeError("an edited recipe must change the badge alone")
    badge.write_bytes(original)
    build(out)
    print("an edited recipe reaches the frame: ok", flush=True)


def expect(out, wrong, step):
    found = wrong_pixels(out)
    if found != wrong:
        raise RuntimeError(f"{step}: wrong pixels in {sorted(found)}, expected {sorted(wrong)}")
    print(f"{step}: ok", flush=True)


def edit(path, old, new):
    data = path.read_bytes()
    if data.count(old) != 1:
        raise RuntimeError(f"{path}: {old!r} must occur once")
    path.write_bytes(data.replace(old, new))
    return data


def check_rebake(source, out):
    materials = source / "materials"
    bundle = out / "materials/game.bundle"
    baked = bundle.read_bytes()
    if "Baking" in build(out):
        raise RuntimeError("a build without edits bakes again")

    picture = materials / "scanlines.png"
    original = picture.read_bytes()
    shutil.copyfile(ROOT / "engine/material/library/noise.png", picture)
    build(out)
    expect(out, {"scanlines"}, "edited PNG reaches the frame")
    picture.write_bytes(original)
    build(out)
    if bundle.read_bytes() != baked:
        raise RuntimeError("the restored PNG bakes a different bundle")

    shader = edit(materials / "game.wgsl", b"aux_at(s).r < s.p0.x", b"aux_at(s).r >= s.p0.x")
    build(out)
    expect(out, {"library dissolve"}, "edited effect reaches the frame")
    (materials / "game.wgsl").write_bytes(shader)
    build(out)
    expect(out, set(), "restored sources")


def check_broken_effect(source, out):
    shader = source / "materials/game.wgsl"
    line = shader.read_text(encoding="utf-8").splitlines().index("    let c = sprite_color(s);") + 1
    original = edit(shader, b"let c = sprite_color(s);", b"let c = sprite_colour(s);")
    output = build(out, accepted=1)
    if not re.search(rf"game\.wgsl:{line}:\d+: error:", output):
        raise RuntimeError(f"the error does not name game.wgsl:{line}\n{output}")
    print(f"broken effect names game.wgsl:{line}: ok", flush=True)
    shader.write_bytes(original)


def check_shapes(source, out):
    materials = source / "materials"
    shader = (materials / "game.wgsl").read_bytes()
    marked = (materials / "game.mat").read_bytes()
    for name in ("mesh_place", "ribbon_way"):
        (materials / "game.mat").write_bytes(marked)
        (materials / "game.wgsl").write_bytes(shader + f"\nfn {name}() {{}}\n".encode())
        build(out)
        edit(materials / "game.mat", b"| fs_scanlines | alpha", b"| fs_scanlines | alpha | shapes")
        output = build(out, accepted=1)
        if not re.search(rf"game\.wgsl:.*error:.*{name}", output):
            raise RuntimeError(f"the refusal does not name {name}\n{output}")
    (materials / "game.wgsl").write_bytes(shader)
    output = build(out)
    counted = {int(n) for n in re.findall(r"validated 2 material\(s\) in (\d+) pipeline\(s\)", output)}
    if counted != {12}:
        raise RuntimeError(f"two targets of two effects, one marked, make 12 pipelines, not {counted}\n{output}")
    (materials / "game.mat").write_bytes(marked)
    print("an effect that breaks shapes alone is refused once marked: ok", flush=True)


def check(engine_build, work):
    prefix = work / "sdk"
    install(engine_build, prefix, "sdk")
    check_inventory(prefix)
    source = work / "example"
    shutil.copytree(EXAMPLE, source)
    out = work / "build"
    run(*configure(source, prefix, out))
    print(build(out), end="")
    capture(out / f"sdk_consumer{EXE}")
    if (out / "materials/library.bundle").read_bytes() != (prefix / "share/like-nes/library.bundle").read_bytes():
        raise RuntimeError("SDK library.bundle changed")
    expect(out, set(), "installed SDK draws the effects")
    check_own_pass(source, out)
    check_rebake(source, out)
    check_broken_effect(source, out)
    check_shapes(source, out)
    check_cases(prefix, EXAMPLE / "materials", work / "cases")
    print(f"sdk-materials gate: PASS ({SYSTEM[platform.system()]})")


def main():
    py_utf8.enable()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine-build", type=Path, required=True)
    parser.add_argument("--work-parent", type=Path)
    args = parser.parse_args()
    engine_build = args.engine_build.resolve()
    run("cmake", "--build", engine_build, "--config", "Release", "--target", "like_nes_sdk", "--parallel", "4")
    with tempfile.TemporaryDirectory(prefix="materials-sdk-", dir=args.work_parent) as temp:
        check(engine_build, Path(temp))


if __name__ == "__main__":
    main()
