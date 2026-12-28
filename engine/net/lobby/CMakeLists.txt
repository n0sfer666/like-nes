add_library(net_lobby STATIC net_lobby.cpp net_lobby_host.cpp net_lobby_wire.cpp)
target_include_directories(net_lobby PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(net_lobby PUBLIC net_core PRIVATE asset_hash)
set_target_properties(net_lobby PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_executable(net_lobby_test net_lobby_test.cpp)
target_link_libraries(net_lobby_test PRIVATE net_lobby)
