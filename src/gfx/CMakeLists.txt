add_library(oac_gfx STATIC src/device.cpp src/debug_view.cpp src/camera.cpp src/screen2d.cpp)
target_include_directories(oac_gfx PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_gfx PUBLIC oac_model oac_render SDL3::SDL3 oac_flags)
# The text of the screen-space layer (Font::blitString's strings).
find_package(SDL3_ttf CONFIG REQUIRED)
target_link_libraries(oac_gfx PRIVATE SDL3_ttf::SDL3_ttf)
