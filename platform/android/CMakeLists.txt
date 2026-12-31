# Мобильная оболочка собирается под тулчейном из корневого CMake.

set(GLUE ${CMAKE_ANDROID_NDK}/sources/android/native_app_glue)
# Чужой C-код NDK: строгие флаги дерева (cmake/warnings.cmake) судят наш код, а не его.
add_library(native_app_glue STATIC ${GLUE}/android_native_app_glue.c)
target_include_directories(native_app_glue PUBLIC ${GLUE})
like_nes_vendored_target(native_app_glue)
like_nes_vendored_headers(native_app_glue)
target_compile_definitions(native_app_glue PRIVATE ANativeActivity_onCreate=like_nes_glue_onCreate)

set(MOBILE ${CMAKE_SOURCE_DIR}/platform/mobile)
set(ANDROID_SHELL native_main.cpp android_host.cpp apk_assets.cpp stdout_logcat.cpp
  android_window.cpp android_window_jni.cpp android_touch.cpp android_lifecycle.cpp)
list(TRANSFORM ANDROID_SHELL PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/)

# Оболочка — библиотекой: вход native_app_glue, ANativeWindow и жизненный
# цикл поверхности не знают, какую mobile::Game им отдаст make_game() цели. gpu.cpp едет здесь, а не
# в игре: контекст поднимает оболочка, до того как игра появится.
add_library(like_nes_mobile STATIC ${ANDROID_SHELL}
  ${CMAKE_SOURCE_DIR}/engine/render/gpu.cpp ${CMAKE_SOURCE_DIR}/engine/render/gpu_wait.cpp)
target_include_directories(like_nes_mobile PUBLIC ${MOBILE} ${CMAKE_SOURCE_DIR}/engine/render)
target_link_libraries(like_nes_mobile PUBLIC webgpu framework_haptic PRIVATE platform_core native_app_glue android log)
