add_library(framework_graphics_import STATIC clip_parts.cpp aseprite_parse.cpp aseprite_frames.cpp
  aseprite_tags.cpp aseprite_slices.cpp aseprite_clip.cpp sheet_parse.cpp layer_cover.cpp font_import.cpp
  shape_import.cpp shape_text.cpp recipe_import.cpp recipe_fields.cpp recipe_ribbon_import.cpp outline_line.cpp outline_path.cpp outline_flatten.cpp outline_cross.cpp outline_border.cpp outline_ears.cpp
  outline_holes.cpp outline_flip.cpp outline_corner.cpp outline_walls.cpp outline_probe.cpp
  outline_apart.cpp outline_relief.cpp outline_split.cpp outline_thick.cpp outline_room.cpp
  outline_mesh.cpp outline_bake.cpp trim_strip.cpp trim_bake.cpp)
target_include_directories(framework_graphics_import PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(framework_graphics_import PUBLIC framework_graphics framework_tiled)

foreach(t framework_graphics_clip_bake_test framework_graphics_clip_import_test framework_graphics_clip_rotation_test
    framework_graphics_clip_import_refusal_test framework_graphics_clip_read_test
    framework_graphics_layer_cover_test framework_graphics_zone_test framework_graphics_font_test framework_graphics_font_import_test
    framework_graphics_text_layout_test framework_graphics_shape_mesh_test
    framework_graphics_recipe_test framework_graphics_recipe_refusal_test framework_graphics_ribbon_import_test framework_graphics_ribbon_section_test
    framework_graphics_ribbon_line_test framework_graphics_ribbon_refusal_test framework_graphics_shape_import_test framework_graphics_shape_import_refusal_test
    framework_graphics_shape_outline_test framework_graphics_shape_thick_test framework_graphics_trim_test
    framework_graphics_trim_section_test)
  add_executable(${t} ${t}.cpp)
  target_link_libraries(${t} PRIVATE framework_graphics_import)
  target_include_directories(${t} PRIVATE
    $<TARGET_PROPERTY:platform_core,INTERFACE_INCLUDE_DIRECTORIES>)
endforeach()
