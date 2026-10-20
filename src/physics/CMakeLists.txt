add_library(oac_physics STATIC src/core.cpp src/rigid_body.cpp src/drive_loop.cpp src/engine.cpp src/car_body.cpp)
target_include_directories(oac_physics PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_physics PUBLIC oac_core oac_config oac_ode PRIVATE oac_flags oac_fp)
