add_library(oac_config STATIC src/ini.cpp src/curve.cpp)
target_include_directories(oac_config PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_config PUBLIC oac_core)
