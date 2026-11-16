add_library(framework_tune STATIC tune_text.cpp tune_section.cpp tune_reload.cpp)
target_include_directories(framework_tune PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(framework_tune PUBLIC framework_core platform_core)

foreach(test tune_test tune_reload_test)
  add_executable(framework_${test} ${test}.cpp)
  target_link_libraries(framework_${test} PRIVATE framework_tune)
endforeach()
