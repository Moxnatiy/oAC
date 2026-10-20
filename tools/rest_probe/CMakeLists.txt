add_executable(rest_probe main.cpp)
target_link_libraries(rest_probe PRIVATE oac_physics oac_telemetry oac_vfs oac_config oac_model oac_flags)
