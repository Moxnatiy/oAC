# frustum_oracle: render/frustum.h against acs.exe's own functions through
# ode_oracle's op 9 (main.cpp).
add_executable(frustum_oracle main.cpp)
target_link_libraries(frustum_oracle PRIVATE oac_render oac_ode oac_config oac_flags)
target_include_directories(frustum_oracle PRIVATE ${CMAKE_SOURCE_DIR}/tools/ode_oracle
  ${CMAKE_SOURCE_DIR}/third_party/ode/ode/src)
