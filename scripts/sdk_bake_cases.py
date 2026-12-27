"""Configure-time cases of like_nes_bake_materials for check_sdk_materials.py."""

from concurrent.futures import ThreadPoolExecutor

from sdk_consumer_lib import ROOT, attempt, configure


HEAD = """cmake_minimum_required(VERSION 3.21)
project(bake_case LANGUAGES CXX)
find_package(like-nes 0.2 CONFIG REQUIRED)
add_executable(probe probe.cpp)
"""
GOOD = "MATERIALS game.mat EFFECTS game.wgsl OUT game.bundle"
MOBILE = (ROOT / "cmake/like_nes_mobile_app.cmake").as_posix()
REFUSED = {
    "no-target": (f"like_nes_bake_materials(ghost {GOOD})", "'ghost' is not a target"),
    "no-effects": ("like_nes_bake_materials(probe MATERIALS game.mat OUT game.bundle)", "usage like_nes_bake_materials("),
    "extra-word": (f"like_nes_bake_materials(probe {GOOD} STRICT)", "usage like_nes_bake_materials("),
    "empty-textures": (f"like_nes_bake_materials(probe {GOOD} TEXTURES)", "TEXTURES needs a manifest"),
    "lost-materials": ("like_nes_bake_materials(probe MATERIALS lost.mat EFFECTS game.wgsl OUT game.bundle)",
                       "MATERIALS not found: "),
    "lost-effects": ("like_nes_bake_materials(probe MATERIALS game.mat EFFECTS lost.wgsl OUT game.bundle)",
                     "EFFECTS not found: "),
    "lost-textures": (f"like_nes_bake_materials(probe {GOOD} TEXTURES lost.manifest)", "TEXTURES not found: "),
    "out-with-path": ("like_nes_bake_materials(probe MATERIALS game.mat EFFECTS game.wgsl OUT sub/game.bundle)",
                      "must be a file name"),
    "library-name": ("like_nes_bake_materials(probe MATERIALS game.mat EFFECTS game.wgsl OUT Library.bundle)",
                     "collides with a bundle"),
    "shared-name": ("like_nes_bake(probe MANIFEST textures.manifest OUT game.bundle)\n"
                    f"like_nes_bake_materials(probe {GOOD})", "collides with a bundle"),
    "mobile-without-host": (f'set(LIKE_NES_ASSETC "")\nlike_nes_bake_materials(probe {GOOD})',
                            "pass -DLIKE_NES_HOST_PREFIX="),
}
ACCEPTED = {
    "mobile-assets": (f'include("{MOBILE}")\nset(CMAKE_SYSTEM_NAME Android)\n'
                      "like_nes_bake(probe MANIFEST textures.manifest OUT art.bundle)\n"
                      f"like_nes_bake_materials(probe {GOOD})\n"
                      "get_target_property(assets probe LIKE_NES_ASSETS)\n"
                      "foreach(asset IN LISTS assets)\n  get_filename_component(name \"${asset}\" NAME)\n"
                      "  list(APPEND names ${name})\nendforeach()\n"
                      'message(STATUS "assets: ${names}")', "assets: art.bundle;library.bundle;game.bundle"),
}


def check_case(prefix, sources, work, name, body, expected, refused):
    root = work / name
    root.mkdir(parents=True)
    for source in ("game.mat", "game.wgsl", "textures.manifest", "scanlines.png"):
        (root / source).write_bytes((sources / source).read_bytes())
    (root / "probe.cpp").write_text("int main() { return 0; }\n", encoding="utf-8")
    (root / "CMakeLists.txt").write_text(HEAD + body + "\n", encoding="utf-8")
    code, output = attempt(*configure(root, prefix, root / "build"), timeout=120)
    if (code != 0) != refused or expected not in " ".join(output.split()):
        raise RuntimeError(f"{name}: expected {expected!r}, exit {code}\n{output}")
    return f"{name}: ok"


def check_cases(prefix, sources, work):
    cases = [(name, *case, True) for name, case in REFUSED.items()]
    cases += [(name, *case, False) for name, case in ACCEPTED.items()]
    with ThreadPoolExecutor(max_workers=4) as pool:
        for line in pool.map(lambda case: check_case(prefix, sources, work, *case), cases):
            print(line, flush=True)
