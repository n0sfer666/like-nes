# --- Render-вертикаль (спека #2): deferred+forward, HDR/bloom, offscreen golden ---
add_library(render_types INTERFACE)
target_include_directories(render_types INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
# Кадр оконной петли из поверхности (аудит #21 A·3·6) — отдельно от render_core: shell'ы на imgui
# render_core не линкуют и компилируют gpu.cpp сами.
add_library(render_surface STATIC surface_frame.cpp)
target_include_directories(render_surface PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(render_surface PUBLIC webgpu)

add_library(render_shape_gpu STATIC gpu_util.cpp shape_pipeline.cpp field_pipeline.cpp mesh_pipeline.cpp ribbon_pipeline.cpp)
target_link_libraries(render_shape_gpu PUBLIC render_types webgpu PRIVATE material_core)

add_library(render_core STATIC
  gpu.cpp gpu_wait.cpp arena.cpp scene.cpp sprite.cpp
  shaders_gbuffer.cpp shaders_lighting.cpp
  shaders_post.cpp renderer.cpp renderer_pipelines.cpp
  renderer_forward.cpp renderer_bloom.cpp capture.cpp
  quad_batch.cpp quad_pipeline.cpp quad_materials.cpp quad_trims.cpp material_set.cpp material_bundle.cpp
  field_make.cpp field_shape.cpp field_list.cpp draw_list.cpp field_batch.cpp draw_runs.cpp
  shape_check.cpp shape_effects.cpp shape_frame.cpp mesh_list.cpp mesh_middles.cpp mesh_batch.cpp
  ribbon_list.cpp ribbon_curves.cpp ribbon_segments.cpp ribbon_bounds.cpp ribbon_dash.cpp ribbon_texture.cpp
  ribbon_batch.cpp ribbon_draw.cpp live_ribbon.cpp
  pass_times.cpp tick_slot.cpp tick_scale.cpp pass_timer.cpp frame_copy.cpp game_pass.cpp draw_frame.cpp)
target_include_directories(render_core SYSTEM PUBLIC ${stb_SOURCE_DIR})   # stb — сторонний, не варнить
target_link_libraries(render_core PUBLIC render_types render_shape_gpu material_gpu asset_view engine_core webgpu render_surface)
like_nes_vendored_object(stb_impl_vendored stb_impl.cpp)   # TU целиком — реализация stb, ни строки нашей
target_include_directories(stb_impl_vendored SYSTEM PRIVATE ${stb_SOURCE_DIR})
target_link_libraries(render_core PRIVATE stb_impl_vendored)

add_executable(render_demo demo_main.cpp)
target_link_libraries(render_demo PRIVATE render_core platform_core webgpu glfw3webgpu)   # glfw — транзитивно (без дубля)
target_copy_webgpu_binaries(render_demo)
reproducible_rpath(render_demo)

# Headless T4-гейт: offscreen epsilon/perceptual golden (без окна, для CI).
add_executable(render_golden golden_main.cpp)
target_link_libraries(render_golden PRIVATE render_core platform_core webgpu)
target_copy_webgpu_binaries(render_golden)
reproducible_rpath(render_golden)

# Потолок арены транзитных целей (аудит #21 A·3·13) — на живом устройстве, headless, на трёх ОС.
add_executable(render_arena_test arena_test_main.cpp)
target_link_libraries(render_arena_test PRIVATE render_core webgpu)
target_copy_webgpu_binaries(render_arena_test)
reproducible_rpath(render_arena_test)

# Статус поверхности → действие оконной петли (аудит #21 A·3·6, A·3·11) — чистая функция, без GPU.
add_executable(render_surface_frame_test surface_frame_test.cpp)
target_link_libraries(render_surface_frame_test PRIVATE render_surface)
target_copy_webgpu_binaries(render_surface_frame_test)
reproducible_rpath(render_surface_frame_test)

foreach(name wait release)
  add_executable(render_gpu_${name}_test gpu_${name}_test.cpp gpu_${name}_fake.cpp)
  target_include_directories(render_gpu_${name}_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:webgpu,INTERFACE_INCLUDE_DIRECTORIES>)
endforeach()
target_sources(render_gpu_wait_test PRIVATE gpu_wait.cpp)
target_sources(render_gpu_release_test PRIVATE gpu.cpp tick_slot.cpp)

add_executable(render_material_bundle_test material_bundle_test.cpp)
target_link_libraries(render_material_bundle_test PRIVATE render_core material_bake asset_core)
target_copy_webgpu_binaries(render_material_bundle_test)
reproducible_rpath(render_material_bundle_test)

# Ядро ImGui + glfw + WebGPU-бэкенд + общая оконная обвязка (wgpu_imgui). Оба shell'а
# (plugin + editor) рендерят через WebGPU — без deprecated OpenGL. OFF в headless CI.
if(PLUGIN_UI)
  # Сам imgui — сторонний; наша в цели только обвязка wgpu_imgui.cpp, она остаётся строгой.
  like_nes_vendored_object(imgui_vendored
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_wgpu.cpp)
  target_include_directories(imgui_vendored SYSTEM PRIVATE
    ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
  target_compile_definitions(imgui_vendored PRIVATE IMGUI_IMPL_WEBGPU_BACKEND_WGPU)
  # У OBJECT-цели нет шага линковки: отсюда едут заголовки и флаги в компиляцию объектов.
  target_link_libraries(imgui_vendored PRIVATE glfw webgpu)

  add_library(imgui STATIC wgpu_imgui.cpp)
  target_link_libraries(imgui PRIVATE imgui_vendored)
  target_include_directories(imgui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
  # SYSTEM: заголовки imgui чужие, а wgpu_imgui.cpp в этой же цели — наш и строгий. Без SYSTEM
  # диагностика из чужого заголовка вменяется нам и валит гейт при любом бампе зависимости.
  target_include_directories(imgui SYSTEM PUBLIC
    ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
  target_link_libraries(imgui PUBLIC glfw webgpu render_surface)
  target_compile_definitions(imgui PUBLIC IMGUI_IMPL_WEBGPU_BACKEND_WGPU)   # wgpu-native, не Dawn
endif()

# Первый потребитель материалов (решение 6 спеки #18): библиотека эффектов, нарисованная через
# кэш. Живёт в render, а не в material, по направлению зависимости — рисующий знает про материалы,
# материалы про рисующего не знают (инвариант 1 спеки #14).
# Сцена, текстуры и offscreen-кадр вынесены в БИБЛИОТЕКУ, а не собираются в голден-цель: тем же
# кадром рисует превью материалов в редакторе (гейт 3 спеки #18, половина «в редакторе»), и второй
# реализацией он разъехался бы с голденом ровно в том, что голден и проверяет.
add_library(material_preview STATIC material_scene.cpp material_textures.cpp material_frame.cpp)
target_include_directories(material_preview PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(material_preview PUBLIC render_core material_gpu webgpu PRIVATE asset_view asset_hash)

add_executable(material_golden material_golden_main.cpp)
target_link_libraries(material_golden PRIVATE material_preview material_bake
  platform_core webgpu)
target_copy_webgpu_binaries(material_golden)
reproducible_rpath(material_golden)

# Гейт 3 спеки #18: горячая замена библиотеки. Отдельной целью от `material_golden`, а не флагом
# в нём: предмет здесь другой — не кадр и не счётчики батчинга, а ЖИВУЧЕСТЬ сцены после битой
# правки, — и в логе обязано стоять имя упавшего гейта, а не «что-то в материалах».
add_executable(material_hot_reload material_hot_reload_main.cpp)
target_link_libraries(material_hot_reload PRIVATE render_core material_hot material_bake
  platform_core webgpu)
target_copy_webgpu_binaries(material_hot_reload)
reproducible_rpath(material_hot_reload)

foreach(test draw_list field_list mesh_list ribbon_list ribbon_shape ribbon_segments ribbon_curves ribbon_bounds
             ribbon_dash ribbon_texture live_ribbon)
  add_executable(render_${test}_test ${test}_test.cpp)
  target_link_libraries(render_${test}_test PRIVATE render_core)
  target_copy_webgpu_binaries(render_${test}_test)
  reproducible_rpath(render_${test}_test)
endforeach()

# Проход освещения по ТАБЛИЦЕ (гейт 7 спеки #18, вертикаль 3). Библиотекой, а не частью
# `render_core`: тот держит PoC-тракт с `array<vec4f, 6>`, где число источников — свойство типа в
# шейдере, и слив их в одну цель, мы бы протащили эту шестёрку в потребителей нового прохода.
# Зависимость односторонняя — рисующий знает про свет, свет про рисующего не знает.
add_library(light_render STATIC light_pass.cpp shaders_light.cpp light_frame.cpp
            slot_pass.cpp shaders_slot.cpp slot_textures.cpp)
target_include_directories(light_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(light_render PUBLIC light_core material_preview render_core webgpu PRIVATE asset_hash)

# Гейт 7: голден на Metal у владельца, `--selftest` на трёх ОС. Утверждения вынесены в
# `light_checks.cpp` отдельной целью-исходником: то, что портируемо, обязано читаться отдельно от
# сверки с эталонным PNG, иначе «selftest прошёл» и «картинка совпала» смешиваются в одном файле.
add_executable(light_golden light_golden_main.cpp light_checks.cpp shadow_checks.cpp)
target_link_libraries(light_golden PRIVATE light_render light_bake material_bake platform_core
  webgpu)
target_copy_webgpu_binaries(light_golden)
reproducible_rpath(light_golden)

add_library(render_load_core STATIC
  load/load_adapter.cpp load/load_device.cpp load/load_times.cpp
  load/load_measure.cpp load/load_gpu.cpp load/load_fullscreen.cpp load/load_blur.cpp
  load/load_quads.cpp load/load_overdraw.cpp load/load_scene.cpp load/load_mesh.cpp
  load/load_prices.cpp load/load_report.cpp load/load_effects.cpp load/load_shapes.cpp
  load/load_shape_prices.cpp)
target_include_directories(render_load_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/load)
target_link_libraries(render_load_core PUBLIC light_render light_bake render_core webgpu PRIVATE material_bake)

add_executable(render_load load/load_main.cpp load/load_window.cpp)
target_link_libraries(render_load PRIVATE render_load_core webgpu glfw3webgpu)
target_copy_webgpu_binaries(render_load)
reproducible_rpath(render_load)

add_executable(render_load_test load/render_load_test.cpp load/load_logic_checks.cpp
  load/load_device_checks.cpp load/load_surface_checks.cpp load/load_shape_checks.cpp
  load/load_price_checks.cpp)
target_link_libraries(render_load_test PRIVATE render_load_core webgpu)
target_copy_webgpu_binaries(render_load_test)
reproducible_rpath(render_load_test)
