# render: KunosSim's renderer over kgl (docs/functions/KunosSim.md) — the
# constant buffers, the shaders, GraphicsManager, GLRenderer.
add_library(oac_render STATIC src/cbuffer.cpp src/shader.cpp src/shader_manager.cpp src/graphics_manager.cpp src/gl_renderer.cpp
  src/scene.cpp src/scene_kn5.cpp src/resource_store.cpp src/frustum.cpp src/pvs_processor.cpp src/camera_pass.cpp src/shadow_maps.cpp
  src/shape_builder.cpp src/sky_box.cpp src/animation.cpp src/spline_strip_builder.cpp src/camera.cpp src/camera_mouse_control_base.cpp src/cube_map_renderer.cpp src/weather_generator.cpp
  src/render_target.cpp)
target_include_directories(oac_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_render PUBLIC oac_kgl oac_core oac_model oac_config oac_kscommon oac_xm oac_flags oac_fp)
