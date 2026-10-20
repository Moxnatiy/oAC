add_library(oac_core INTERFACE)
target_include_directories(oac_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_core INTERFACE oac_flags oac_fp)
