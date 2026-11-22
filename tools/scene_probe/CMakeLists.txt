add_executable(scene_probe main.cpp)
target_link_libraries(scene_probe PRIVATE oac_render oac_model oac_gfx SDL3::SDL3 oac_flags)
