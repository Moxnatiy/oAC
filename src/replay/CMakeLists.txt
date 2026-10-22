add_library(oac_replay STATIC src/acr.cpp)
target_include_directories(oac_replay PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_replay PUBLIC oac_core)
