add_executable(replay_drive main.cpp)
target_link_libraries(replay_drive PRIVATE oac_physics oac_replay oac_vfs oac_config oac_model oac_flags)
