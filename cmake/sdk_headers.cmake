# Публичные заголовки SDK — явным списком, без glob: новый публичный заголовок — решение, а не
# случайность (спека #24, В1). Пути относительно engine/, ставятся в include/like-nes/<каталог>.
# Внутренние (renderer_internal, shaders*, gpu_util, win32_*, platform_capture, platform_net_native),
# тестовые (*_scene, *probe*, *_lcg, *_load, *_observed, *_toy) и заголовки целей вне SDK сюда не
# входят; замкнутость набора по #include проверяет install_sdk.cmake при конфигурировании.

set(LIKE_NES_SDK_HEADERS
  core/fixed.hpp core/sim_tick.hpp
  audio/audio_types.hpp audio/audio_spsc.hpp audio/fix_math.hpp audio/limiter.hpp audio/voice.hpp
  audio/mixer.hpp audio/audio_engine.hpp audio/decoder.hpp audio/vorbis_reader.hpp
  audio/audio_stereo_ring.hpp
  audio/music_intent.hpp
  audio/music_track.hpp audio/music_stats.hpp audio/music_stream.hpp
  audio/device.hpp
  asset/hash.hpp asset/format.hpp asset/bundle_view.hpp asset/bundle_lookup.hpp asset/premultiply.hpp
  platform/platform_args.hpp platform/platform_env.hpp platform/platform_export.h
  platform/platform_fs.hpp platform/platform_guard.hpp platform/platform_io.hpp platform/platform_haptic.hpp platform/platform_save.hpp
  platform/platform_module.hpp platform/platform_noinline.hpp platform/platform_path.hpp
  platform/platform_process.hpp platform/platform_redact.hpp platform/platform_shmem.hpp
  platform/platform_watch.hpp
  platform/platform_net.hpp platform/platform_net_discovery.hpp
  net/net_link.hpp net/net_ack_window.hpp net/net_wire.hpp
  net/net_session_wire.hpp
  net/net_relay_wire.hpp net/net_relay_client.hpp net/net_peer_path.hpp
  input/action_layout.hpp input/action_map.hpp input/action_shared.hpp input/codes.hpp
  input/device_state.hpp input/input_buffer.hpp input/input_engine.hpp
  input/input_spsc.hpp input/input_types.hpp input/player_assign.hpp input/source.hpp
  render/arena.hpp render/gpu.hpp render/render_capture.hpp render/render_sprite.hpp
  render/surface_frame.hpp render/quad_batch.hpp render/quad_types.hpp render/material_set.hpp
  render/draw_area.hpp render/draw_frame.hpp render/frame_copy.hpp render/game_pass.hpp
  render/pass_timer.hpp render/tick_slot.hpp
  render/draw_list.hpp render/draw_runs.hpp render/field_batch.hpp render/field_list.hpp
  render/field_make.hpp render/field_shape.hpp render/field_types.hpp render/mesh_batch.hpp render/mesh_list.hpp
  render/pass_format.hpp render/mesh_middles.hpp
  render/mesh_types.hpp render/shape_effects.hpp render/shape_effect_types.hpp render/shape_frame.hpp
  render/shape_material.hpp
  render/live_ribbon.hpp render/ribbon_batch.hpp render/ribbon_curves.hpp render/ribbon_list.hpp render/ribbon_path.hpp render/ribbon_segments.hpp render/ribbon_types.hpp
  framework/core/fixmath.hpp framework/core/fixtrig.hpp framework/core/schedule.hpp framework/core/frame_stats.hpp
  framework/core/stage.hpp framework/core/text_fields.hpp framework/core/utf8_decode.hpp
  framework/core/credits_format.hpp framework/core/credits_read.hpp framework/core/credits_bake.hpp
  framework/core/ent_id.hpp framework/core/world_rng.hpp
  framework/tune/tune.hpp framework/tune/tune_reload.hpp
  framework/input/pad_profile.hpp framework/input/pad_registry.hpp framework/input/player_layout.hpp
  framework/input/preset_axes.hpp framework/input/preset_bake.hpp
  framework/input/preset_format.hpp framework/input/preset_parse.hpp
  framework/input/presets.hpp framework/input/profile_file.hpp framework/input/rebind_session.hpp
  framework/input/rebind_store.hpp framework/input/source_names.hpp
  framework/input/stick.hpp framework/input/flick.hpp framework/input/action_buffer.hpp
  framework/physics/axis_terms.hpp framework/physics/body.hpp framework/physics/broadphase.hpp
  framework/physics/cast.hpp framework/physics/contact.hpp framework/physics/counters.hpp
  framework/physics/distance.hpp framework/physics/event_hash.hpp framework/physics/events.hpp
  framework/physics/filter.hpp framework/physics/gap.hpp framework/physics/hash_mix.hpp
  framework/physics/impulse.hpp framework/physics/island.hpp framework/physics/mass.hpp
  framework/physics/narrowphase.hpp framework/physics/nearest.hpp framework/physics/pendulum.hpp
  framework/physics/physics_cache.hpp framework/physics/physics_query.hpp
  framework/physics/physics_world.hpp framework/physics/prepare.hpp
  framework/physics/query_index.hpp framework/physics/rest.hpp framework/physics/sat.hpp
  framework/physics/shape.hpp framework/physics/snapshot.hpp
  framework/physics/solver.hpp framework/physics/state_hash.hpp framework/physics/sweep_order.hpp
  framework/physics/units.hpp
  framework/kinematic/path_follow.hpp framework/kinematic/movers.hpp
  framework/kinematic/movers_snapshot.hpp framework/kinematic/movers_hash.hpp
  framework/tilemap/grid.hpp framework/tilemap/map_bake.hpp framework/tilemap/map_format.hpp
  framework/tilemap/map_read.hpp framework/tilemap/tile_rules.hpp
  framework/tilemap/tile_shape.hpp framework/tilemap/tilemap_query.hpp
  framework/core/section_bake.hpp framework/core/section_format.hpp framework/core/section_open.hpp
  framework/tilemap/visual_format.hpp framework/tilemap/visual_read.hpp
  framework/tilemap/visual_texels.hpp framework/tilemap/object_format.hpp
  framework/tilemap/object_read.hpp
  framework/kinematic/kinematic_body.hpp framework/kinematic/collision.hpp
  framework/kinematic/push.hpp framework/kinematic/slide.hpp framework/kinematic/support.hpp
  framework/graphics/atlas_bake.hpp framework/graphics/atlas_format.hpp
  framework/graphics/atlas_read.hpp framework/graphics/camera.hpp framework/graphics/camera_autoscroll.hpp framework/graphics/clip.hpp
  framework/graphics/debug_draw.hpp framework/graphics/graphics_sprite.hpp
  framework/graphics/machine.hpp framework/graphics/nine_slice.hpp
  framework/graphics/particles.hpp framework/graphics/player.hpp
  framework/graphics/tile_draw.hpp framework/graphics/viewport.hpp framework/graphics/viewport_fit.hpp framework/graphics/viewport_settings.hpp
  framework/graphics/layer_draw.hpp framework/graphics/gpu/layer_quads.hpp
  framework/graphics/gpu/shape_place.hpp framework/graphics/gpu/shape_meshes.hpp framework/graphics/gpu/sprite_draws.hpp
  framework/graphics/sprite_flip.hpp framework/graphics/clip_format.hpp
  framework/graphics/clip_read.hpp framework/graphics/clip_bake.hpp
  framework/graphics/shape_format.hpp framework/graphics/shape_read.hpp framework/graphics/shape_bake.hpp
  framework/graphics/recipe_format.hpp framework/graphics/recipe_read.hpp framework/graphics/recipe_bake.hpp
  framework/graphics/ribbon_format.hpp framework/graphics/ribbon_read.hpp framework/graphics/ribbon_bake.hpp
  framework/graphics/gpu/recipe_book.hpp framework/graphics/gpu/ribbon_lines.hpp
  framework/graphics/trim_format.hpp framework/graphics/trim_read.hpp
  framework/graphics/gpu/trim_meshes.hpp
  framework/graphics/clip_debug.hpp framework/graphics/gpu/cel_quads.hpp
  framework/graphics/font_format.hpp framework/graphics/font_read.hpp framework/graphics/font_bake.hpp
  framework/graphics/text_layout.hpp framework/graphics/gpu/text_quads.hpp
  framework/rollback/input_ring.hpp framework/rollback/plan.hpp framework/rollback/session.hpp
  framework/rollback/rollback_timing.hpp
  framework/haptic/haptic.hpp
  framework/ui/strings.hpp framework/ui/strings_format.hpp framework/ui/strings_bake.hpp
  framework/ui/ui_input.hpp
  framework/ui/ui_context.hpp
  framework/music/music_format.hpp framework/music/music_read.hpp framework/music/music_bake.hpp
  framework/save/save.hpp framework/save/save_format.hpp framework/save/save_backend.hpp framework/save/save_slots.hpp
  framework/touch/touch_layout.hpp framework/touch/touch_format.hpp framework/touch/touch_source.hpp
  framework/replay/stream.hpp framework/replay/verify.hpp
  framework/scene/scene_paths.hpp framework/scene/scene_objects.hpp framework/scene/scene_read.hpp framework/scene/scene_object.hpp framework/scene/scene_stack.hpp
  framework/scene/viewport_load.hpp framework/scene/scene_level.hpp framework/scene/level_error.hpp framework/scene/level_load.hpp
)

# Статические цели базового SDK. Граф ссылок Config выводит из целей дерева.
set(LIKE_NES_SDK_STATIC
  audio_core
  framework_save framework_ui framework_music framework_haptic platform_haptic framework_core framework_input framework_touch framework_physics framework_kinematic framework_tilemap
  framework_graphics framework_graphics_tiles framework_graphics_gpu framework_rollback
  framework_scene framework_tune asset_view input_core input_gamepad platform_core render_core
  render_surface render_shape_gpu material_core material_gpu material_diag platform_net platform_discovery net_core)
set(LIKE_NES_SDK_INTERFACE engine_core asset_hash framework_replay render_types)
set(LIKE_NES_SDK_AUDIO_STATIC audio_device)
set(LIKE_NES_SDK_DESKTOP_STATIC input_native glfw glfw3webgpu
  assetc_core asset_core framework_tiled framework_graphics_import framework_json libzstd_static)
set(LIKE_NES_SDK_DESKTOP_HEADERS tools/assetc/assetc_kind.hpp tools/assetc/assetc_manifest_mode.hpp
  tools/assetc/assetc_tune.hpp)
set(LIKE_NES_SDK_MOBILE_STATIC like_nes_mobile)
set(LIKE_NES_SDK_MOBILE_HEADERS platform/mobile/mobile_app.hpp platform/mobile/mobile_host.hpp)
set(LIKE_NES_SDK_ANDROID_STATIC native_app_glue)
# То, что видит игра под like-nes::engine; окно и нативный ввод — отдельно, like-nes::window.
set(LIKE_NES_SDK_ENGINE
  audio_core
  framework_save framework_ui framework_music engine_core asset_hash asset_view platform_core input_core render_core render_surface render_shape_gpu material_core material_gpu material_diag
  framework_haptic framework_core framework_input framework_touch framework_physics framework_kinematic framework_tilemap
  framework_graphics framework_graphics_tiles framework_graphics_gpu framework_rollback
  framework_replay framework_scene framework_tune)

# Отдельные компоненты установки; список базового SDK в них не входит.
set(LIKE_NES_SDK_COMPONENTS local_lobby net_lobby)
set(LIKE_NES_SDK_local_lobby_HEADERS engine/framework/local_lobby/lobby.hpp)
set(LIKE_NES_SDK_net_lobby_HEADERS engine/net/lobby/net_lobby.hpp engine/net/lobby/net_lobby_wire.hpp)
