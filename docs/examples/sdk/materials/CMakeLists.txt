add_executable(sdk_materials main.cpp offscreen.cpp picture.cpp)
target_link_libraries(sdk_materials PRIVATE like-nes::engine)
like_nes_add_game(sdk_materials)
# docs:begin(bake)
like_nes_bake_materials(sdk_materials MATERIALS game.mat EFFECTS game.wgsl
                        OUT game.bundle TEXTURES textures.manifest)
# docs:end(bake)
