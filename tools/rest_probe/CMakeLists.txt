add_executable(rest_probe main.cpp)
target_link_libraries(rest_probe PRIVATE oac_physics oac_telemetry oac_vfs oac_config oac_model oac_flags)
# ODE's internal headers for --world-case (tools/ode_oracle/world_snapshot.h).
target_include_directories(rest_probe PRIVATE ${CMAKE_SOURCE_DIR}/third_party/ode/ode/src)
