add_executable(replay_drive main.cpp)
target_link_libraries(replay_drive PRIVATE oac_physics oac_replay oac_vfs oac_config oac_model oac_flags)
# ODE internal headers for the oracle case helpers (tools/ode_oracle).
target_include_directories(replay_drive PRIVATE ${CMAKE_SOURCE_DIR}/third_party/ode/ode/src)
