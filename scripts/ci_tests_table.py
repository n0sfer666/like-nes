from typing import NamedTuple

MANIFESTS = "engine/plugin/manifests"
NO_SEGV_HOOK = (("ASAN_OPTIONS", "handle_segv=0:abort_on_error=0"),)


class Case(NamedTuple):
    args: tuple = ()
    want: tuple = ("PASS",)
    env: tuple = ()


SYNTHETIC = Case(want=("bundle_hash = 0xc3e9096a23c1235f",))

EXTRA = (
    "audio_golden",
    "editor_selftest",
    "framework_alpha_golden",
    "framework_clip_golden",
    "framework_effect_golden",
    "framework_field_golden",
    "framework_layer_golden",
    "framework_mesh_golden",
    "framework_middle_golden",
    "framework_pass_golden",
    "framework_ribbon_effect_golden",
    "framework_ribbon_golden",
    "framework_shape_effect_golden",
    "framework_rotation_golden",
    "framework_trim_golden",
    "hotreload_host",
    "ide_ipc_selftest",
    "light_golden",
    "material_golden",
    "material_hot_reload",
    "render_golden",
)

SERIAL = (
    "audio_device_test",
    "audio_music_device_test",
    "framework_physics_perf_test",
    "perf_test",
)

SKIP = {
    "asset_transcode_test": "нужен бандл с атласом KTX2, в дереве его нет после удаления старых игр",
    "assetc_tune_test": "пекарь для tune_reload, сам по себе ничего не проверяет",
}

OPTIONAL = {
    "plugin_wasm_host_test": "нет wasmtime в deps/",
    "plugin_wasm_test": "нет wasmtime в deps/",
}

CASES = {
    "ach_steam_test": (
        Case(("{mod:plugin_steam}",)),
        Case(("{mod:plugin_steam}",), env=(("STEAM_STUB_REMOTE", "BOSS_DOWN"),)),
        Case(("{mod:plugin_steam}",), env=(("STEAM_STUB_INIT_FAIL", "1"),)),
        Case(("{mod:plugin_steam}",), env=(("STEAM_STUB_STORE_FAIL", "1"),)),
    ),
    "achievements_test": (Case(want=("0xe728fef199e87fc9",)),),
    "asset_determinism_test": (Case(("{synthetic}",)),),
    "asset_fail_test": (Case(("{tmp}",)),),
    "asset_hot_reload_test": (Case(("{tmp}",)),),
    "asset_test": (Case(("{synthetic}",)),),
    "audio_golden": (Case(want=("PASS", "0x1b54dd84c4e9d75c")),),
    "determinism_test": (Case(want=("0x6c4b121dbb47d13b",)),),
    "framework_alpha_golden": (Case(want=("alpha-golden: PASS",)),),
    "framework_clip_golden": (Case(want=("clip-golden: PASS", "srgb: 0 pixel(s) differ")),),
    "framework_effect_golden": (Case(want=(
        "effect-golden: PASS", "effect-golden: unorm: 0 mismatched", "effect-golden: srgb: 0 mismatched",
        "bundle unorm: 0 mismatched", "bundle srgb: 0 mismatched",
    )),),
    "framework_golden_test": (Case(want=("PASS", "preset-input-hash = 0x416969081dcf230d")),),
    "framework_graphics_anim_test": (Case(want=("PASS", "anim-state hash = 0x8db6e6730e0c446f")),),
    "framework_graphics_shape_import_test": (Case(want=("PASS", "shapes section: 58951 bytes, hash = 0x042fad84d2a668d1")),),
    "framework_graphics_recipe_test": (Case(want=("PASS", "recipes section: 520 bytes, hash = 0xe225611584977b70")),),
    "framework_graphics_ribbon_import_test": (
        Case(want=("PASS", "ribbons section: 978 bytes, hash with recipes = 0x8d3be80bfe779573")),
    ),
    "framework_graphics_trim_section_test": (Case(want=("PASS", "trims section: 265 bytes, hash = 0x69412c9b98b307d4")),),
    "framework_graphics_path_test": (Case(want=(
        "PASS", "camera-path hash = 0x15028037bdca9f22", "camera-view hash = 0xd6c2f15de2ab50f8",
    )),),
    "framework_layer_golden": (Case(want=("layer-golden: PASS", "srgb: 0 pixel(s) differ")),),
    "framework_field_golden": (Case(want=(
        "field-golden: PASS", "field-golden: unorm: 0 mismatched", "field-golden: srgb: 0 mismatched",
        "field-golden: long ellipses: 0 mismatched")),),
    "framework_mesh_golden": (Case(want=(
        "mesh-golden: PASS", "mesh-golden: unorm: 0 mismatched", "mesh-golden: srgb: 0 mismatched")),),
    "framework_middle_golden": (Case(want=(
        "middle-golden: PASS", "unorm: 0 mismatched; by parts: 0, in a corner: 0",
        "srgb: 0 mismatched; by parts: 0, in a corner: 0")),),
    "framework_pass_golden": (Case(want=(
        "pass-golden: PASS", "unorm: 0 mismatched; around empty passes: 0", "srgb: 0 mismatched; around empty passes: 0",
        "unorm with stencil: 0 mismatched; around empty passes: 0", "a used stencil: 0 mismatched",
        "unorm with depth: 0 mismatched; around empty passes: 0",
        "srgb with depth: 0 mismatched; around empty passes: 0")),),
    "framework_shape_effect_golden": (Case(want=(
        "shape-effect-golden: PASS", "unorm: keep: 0 mismatched", "srgb: keep: 0 mismatched",
        "unorm: dye: 0 mismatched", "srgb: dye: 0 mismatched")),),
    "framework_ribbon_effect_golden": (
        Case(args=("gpu",), want=(
            "ribbon-effect-golden: PASS", "builds: way: 0 mismatched", "builds: box: 0 mismatched",
            "unorm: keep: 0 mismatched", "srgb: keep: 0 mismatched", "unorm: dye: 0 mismatched", "srgb: dye: 0 mismatched",
            "path: a ring: 0 wrong", "box: 0 wrong", "rolled: 1,0: 0 wrong",
            "live: dashes: 0 moved", "live: texture: 0 moved", "live: texture in an effect: 0 moved", "live: way: 0 moved",
            "once: 0 mismatched, 0 dyed, 6 pipelines more", "one storage buffer: 0 uncaptured errors")),
        Case(args=("cpu",), want=(
            "ribbon-effect-golden: PASS", "unorm on cpu: keep: 0 mismatched", "srgb on cpu: keep: 0 mismatched",
            "unorm on cpu: dye: 0 mismatched", "srgb on cpu: dye: 0 mismatched",
            "path on cpu: a ring: 0 wrong", "box on cpu: 0 wrong", "rolled on cpu: 1,0: 0 wrong",
            "live on cpu: dashes: 0 moved", "live on cpu: texture: 0 moved",
            "live on cpu: texture in an effect: 0 moved", "live on cpu: way: 0 moved",
            "once on cpu: 0 mismatched, 0 dyed, 6 pipelines more"))),
    "framework_ribbon_golden": (Case(want=(
        "ribbon-golden: PASS", "ribbon-golden: unorm: 0 mismatched", "ribbon-golden: srgb: 0 mismatched",
        "ribbon-golden: unorm on cpu: 0 mismatched", "ribbon-golden: srgb on cpu: 0 mismatched",
        "cull: edges: 0 mismatched", "cull: crowd: 0 mismatched", "cull on cpu: edges: 0 mismatched",
        "cull on cpu: crowd: 0 mismatched", "depth: 0 mismatched", "depth on cpu: 0 mismatched",
        "baked: unorm: 0 mismatched", "baked: srgb: 0 mismatched",
        "baked on cpu: unorm: 0 mismatched", "baked on cpu: srgb: 0 mismatched",
        "once unorm: 0 mismatched", "once srgb: 0 mismatched",
        "once unorm on cpu: 0 mismatched", "once srgb on cpu: 0 mismatched",
        "once crowd: 0 mismatched, 0 drawn twice, 0 mixed", "once crowd on cpu: 0 mismatched, 0 drawn twice, 0 mixed",
        "storage buffers a stage: 2 gpu, 1 cpu, 0 refused")),),
    "framework_rotation_golden": (Case(want=("rotation-golden: PASS",)),),
    "framework_trim_golden": (Case(want=(
        "trim-golden: PASS", "unorm, scale 1.00 + 0.50, 0 deg: 0 mismatched",
        "unorm, scale 2.50 + 0.00, 0 deg: 0 mismatched", "unorm, scale 3.00 + 0.50, 180 deg: 0 mismatched",
        "srgb, scale 1.00 + 0.50, 0 deg: 0 mismatched", "srgb, scale 2.50 + 0.00, 0 deg: 0 mismatched",
        "srgb, scale 3.00 + 0.50, 180 deg: 0 mismatched")),),
    "hotreload_host": (
        Case(("{mod:game_a}", "{mod:game_b}", "{mod:game_crash}"), ("hot-reload PoC: PASS",), NO_SEGV_HOOK),
    ),
    "input_determinism_test": (Case(want=("0xcc26a1897a326f6f",)),),
    "light_golden": (Case(("--selftest",), (
        "light-gpu: PASS",
        "lights: 5 source(s) in the table, 5 uploaded",
        "normals: 5 mapped from the table, 2 flat, 0 naming an unknown asset",
        "occluders: 4 mapped from the table, 3 open, 0 naming an unknown asset",
    )),),
    "material_golden": (Case(("--selftest",), (
        "material-gpu: PASS",
        "warm-up: 3 pipeline(s) for 7 material(s), 0 fallback(s)",
        "in 3 draw call(s)",
    )),),
    "material_hot_reload": (Case(("--work", "{tmp}"), ("hot-reload: PASS",)),),
    "play_spawn_test": (Case(("{exe:game_child}",), env=NO_SEGV_HOOK),),
    "plugin_determinism_test": (
        Case(("{mod:plugin_gravity}", "{mod:plugin_wind}"), ("PASS", "0x7d9a6e60cbed4156")),
    ),
    "plugin_isolation_test": (
        Case(("{mod:plugin_gravity}", "{mod:plugin_wind}", "{mod:plugin_crash}"), env=NO_SEGV_HOOK),
    ),
    "plugin_manifest_test": (Case(tuple(f"{MANIFESTS}/{name}.manifest" for name in (
        "inspector", "console", "bad", "stale", "no_api", "empty_api", "overflow",
        "dup_plugin", "dup_api", "no_panels", "api_typo",
    ))),),
    "plugin_seam_test": (
        Case(("{mod:plugin_gravity}", "{mod:plugin_rle_codec}", "{mod:plugin_multi}")),
    ),
    "plugin_wasm_test": (
        Case(("engine/plugin/wasm/gravity.wat", "{mod:plugin_wind}"),
             ("plugin-wasm: PASS", "WASM golden   = 0x7d9a6e60cbed4156")),
    ),
    "probe_persistence_test": (Case(("{tmp}",)),),
    "render_arena_test": (Case(want=("arena-cap: PASS - 32 slot(s), 2 refusal(s)",)),),
    "render_golden": (Case(("--selftest",)),),
    "save_backend_test": (Case(("{tmp}",)),),
    "save_global_test": (Case(("{tmp}",)),),
    "scene_roundtrip_test": (Case(want=("0x2de54a36e54e0684",)),),
}
