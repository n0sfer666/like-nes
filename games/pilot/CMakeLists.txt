cmake_minimum_required(VERSION 3.21)
project(like_nes_pilot LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
  add_compile_options(/W4 /WX)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

find_package(like-nes 0.2 CONFIG REQUIRED COMPONENTS local_lobby)
if(NOT TARGET like-nes::framework_tune)
  message(FATAL_ERROR "Pilot needs an installed like-nes SDK with the V3 tune module")
endif()

add_library(pilot_sim STATIC
  config/balance.cpp
  src/sim/world.cpp
  src/sim/world_hash.cpp
  src/sim/combat.cpp)
target_include_directories(pilot_sim PUBLIC config src/sim)
target_link_libraries(pilot_sim PUBLIC like-nes::engine)

add_executable(pilot_assetc tools/pilot_assetc.cpp)
target_include_directories(pilot_assetc PRIVATE config)
target_link_libraries(pilot_assetc PRIVATE like-nes::assetc_core like-nes::engine)
like_nes_add_game(pilot_assetc)

add_executable(game_pilot src/host/main.cpp src/host/session.cpp src/host/headless.cpp
  src/host/window.cpp src/host/desktop_input.cpp src/host/renderer.cpp)
target_link_libraries(game_pilot PRIVATE pilot_sim like-nes::window like-nes::local_lobby)
like_nes_add_game(game_pilot)
like_nes_bake(game_pilot MANIFEST pilot.manifest OUT pilot.bundle TOOL pilot_assetc)

include(CTest)
if(BUILD_TESTING)
  add_executable(pilot_sim_test tests/sim_test.cpp)
  target_link_libraries(pilot_sim_test PRIVATE pilot_sim)
  like_nes_add_game(pilot_sim_test)
  add_dependencies(pilot_sim_test game_pilot)
  add_test(NAME pilot_sim COMMAND pilot_sim_test)
endif()
