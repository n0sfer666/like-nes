# Мобильная оболочка собирается под тулчейном из корневого CMake.

# Пустая цель дала бы plist с пустым MinimumOSVersion и cargo без цели — провал поздний и немой.
# Так бывает, если iOS задан toolchain-файлом: platform/mobile/ios_min_os.cmake видит его до project().
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  message(FATAL_ERROR "iOS shell: CMAKE_OSX_DEPLOYMENT_TARGET is empty; pass -DCMAKE_SYSTEM_NAME=iOS or set it explicitly")
endif()

set(MOBILE ${CMAKE_SOURCE_DIR}/platform/mobile)
# Подменяется только живой самопроверкой гейта симулятора: мутант view.mm обязан уронить гейт.
set(LIKE_NES_IOS_VIEW ${CMAKE_CURRENT_SOURCE_DIR}/view.mm CACHE FILEPATH "UIKit view source of the iOS shell")

# Оболочка — библиотекой: вход UIKit, слой Metal и жизненный цикл поверхности
# не знают, какую mobile::Game им отдаст make_game() цели. gpu.cpp едет здесь, а не в игре: контекст
# поднимает оболочка, до того как игра появится.
set(SHELL_SRC app.mm host.mm metal_view.mm touch_probe.mm weak_proxy.mm view_layout.mm view_policy.mm persistence.mm)
list(TRANSFORM SHELL_SRC PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/)
list(APPEND SHELL_SRC ${LIKE_NES_IOS_VIEW})
add_library(like_nes_mobile STATIC ${SHELL_SRC}
  ${CMAKE_SOURCE_DIR}/engine/render/gpu.cpp ${CMAKE_SOURCE_DIR}/engine/render/gpu_wait.cpp)
set_source_files_properties(${SHELL_SRC} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
target_include_directories(like_nes_mobile PUBLIC ${MOBILE} ${CMAKE_SOURCE_DIR}/engine/render)
# Свой каталог — явно: мутант view.mm живой самопроверки лежит вне него, а заголовки ищет здесь.
target_include_directories(like_nes_mobile PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(like_nes_mobile PUBLIC webgpu framework_haptic
  "-framework UIKit" "-framework Metal" "-framework QuartzCore"
  "-framework Foundation" "-framework CoreGraphics" PRIVATE platform_core)
