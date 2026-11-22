# yebis: YEBIS 2's CPU side (Silicon Studio's PPFX inside acs.exe),
# reversed from the binary (docs/functions/yebis.md), over a D3D11-shaped
# seam (d3d.h) with a recording backend for the oracle diff.
add_library(oac_yebis STATIC src/d3d_log.cpp src/d3d_views.cpp src/d3d_recorder.cpp src/acs_image.cpp src/gpu_format.cpp
  src/gpu_surface.cpp src/gpu_texture.cpp src/gpu_buffer.cpp src/gpu_device.cpp src/gpu_math.cpp src/texture_util.cpp
  src/render_texture.cpp src/render_texture_array.cpp src/post_effect_init.cpp src/post_effect.cpp
  src/render_glare.cpp src/texture_pool.cpp src/depth_of_field.cpp
  src/texture_luminance.cpp src/post_effect_sources.cpp src/post_effect_image.cpp src/post_effect_params.cpp
  src/depth_of_field_optics.cpp src/post_effect_update.cpp
  src/post_effect_setters.cpp)
target_include_directories(oac_yebis PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_yebis PUBLIC oac_core oac_flags oac_fp)
