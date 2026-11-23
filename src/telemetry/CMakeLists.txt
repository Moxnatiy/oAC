add_library(oac_telemetry STATIC src/shm_log.cpp src/recorded_controls.cpp src/recorded_driver.cpp)
target_include_directories(oac_telemetry PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_telemetry PUBLIC oac_core oac_physics PRIVATE oac_flags oac_fp)
