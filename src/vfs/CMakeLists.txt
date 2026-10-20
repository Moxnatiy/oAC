add_library(oac_vfs STATIC src/acd.cpp src/car_data.cpp src/dlc.cpp)
target_include_directories(oac_vfs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_vfs PUBLIC oac_core)
