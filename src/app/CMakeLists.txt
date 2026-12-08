# The app's modules apart from main.cpp, so the tests can link them.
add_library(oac_app STATIC benchmark.cpp documents.cpp init_localization.cpp debug_log.cpp video_settings.cpp race_ini_check.cpp
                           car_hints.cpp splash_screen.cpp session_view.cpp esc_menu.cpp race_session.cpp
                           race_control_screen.cpp race_control_session_info.cpp race_control_sp_session.cpp
                           camera_fade.cpp race_manager.cpp race_timing_services.cpp session_result_processor.cpp window_mouse.cpp start_game.cpp starting_lights.cpp sun_animator.cpp physics_session.cpp
                           camera_mode_start.cpp skin_choice.cpp car_animations.cpp car_brake_lights.cpp pit_stop.cpp ideal_line.cpp sim_cubemaps.cpp weather_manager.cpp suspension_avatar.cpp car_fake_shadow.cpp
                           camera_car_manager.cpp virtual_keys.cpp key_script.cpp car_lod_manager.cpp driver_model.cpp camera_on_board.cpp camera_drivable_manager.cpp camera_mouse_control.cpp model_boundaries.cpp car_avatar.cpp car_audio_fmod.cpp car_node_sorter.cpp json_output_file.cpp
                           physics_avatar.cpp physics_drive_thread.cpp track_avatar.cpp app_options.cpp sim.cpp
                           mirror_texture_renderer.cpp car_mirror_manager.cpp virtual_mirror_renderer.cpp)
target_include_directories(oac_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(oac_app PUBLIC oac_gfx oac_ui oac_config oac_model oac_vfs oac_kscommon oac_ksgame oac_replay oac_os oac_physics oac_telemetry oac_audio oac_flags)

add_executable(openasetto main.cpp)
target_link_libraries(openasetto PRIVATE oac_app oac_flags)
