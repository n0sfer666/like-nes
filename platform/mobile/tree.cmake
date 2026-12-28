# Мобильная половина корня: оболочка и мобильный префикс SDK (спека #26, В1).

# Мобильная сборка строит только замыкание оболочки: тесты и демо движка под iOS/Android не
# запускаются, а собранные «на всякий случай» они требовали бы от шва того, чего на телефоне нет.
get_property(dirs DIRECTORY PROPERTY SUBDIRECTORIES)
foreach(dir IN LISTS dirs)
  set_property(DIRECTORY ${dir} PROPERTY EXCLUDE_FROM_ALL TRUE)
endforeach()

include(${CMAKE_SOURCE_DIR}/cmake/licenses.cmake)

string(TOLOWER ${CMAKE_SYSTEM_NAME} shell)
add_subdirectory(${CMAKE_SOURCE_DIR}/platform/${shell})
include(${CMAKE_SOURCE_DIR}/cmake/install_sdk.cmake)
