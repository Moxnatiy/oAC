add_library(oac_gfx STATIC src/device.cpp src/debug_view.cpp src/camera.cpp)
target_include_directories(oac_gfx PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_gfx PUBLIC oac_model SDL3::SDL3 oac_flags)
