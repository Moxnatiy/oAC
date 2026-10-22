add_executable(openasetto main.cpp benchmark.cpp)
target_link_libraries(openasetto PRIVATE oac_gfx oac_config oac_model oac_vfs oac_replay oac_flags)
