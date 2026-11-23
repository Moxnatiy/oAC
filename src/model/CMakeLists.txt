add_library(oac_model STATIC src/kn5.cpp src/kn5_flatten.cpp src/ksanim.cpp src/knh.cpp)
target_include_directories(oac_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_model PUBLIC oac_core)
