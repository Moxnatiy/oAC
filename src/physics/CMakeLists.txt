add_library(oac_physics STATIC src/core.cpp src/rigid_body.cpp src/drive_loop.cpp src/engine.cpp src/car_body.cpp
  src/joints.cpp src/suspension.cpp src/tyre.cpp src/tyre_thermal.cpp src/track_surfaces.cpp src/car.cpp src/setup.cpp src/setup_screen.cpp src/brakes.cpp src/ac_engine.cpp src/drivetrain.cpp src/antiroll_bar.cpp src/steering.cpp src/aero.cpp src/traction_control.cpp src/session_setup.cpp src/abs.cpp src/autoclutch.cpp src/autoshifter.cpp src/autoblip.cpp src/stability_control.cpp src/driving_assists.cpp src/lap_invalidator.cpp src/speed_limiter.cpp src/session.cpp src/ai_spline.cpp)
target_include_directories(oac_physics PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_physics PUBLIC oac_core oac_config oac_model oac_ode oac_vfs PRIVATE oac_flags oac_fp)
