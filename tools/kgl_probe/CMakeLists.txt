add_executable(kgl_probe main.cpp)
target_link_libraries(kgl_probe PRIVATE oac_kgl SDL3::SDL3 oac_flags)
