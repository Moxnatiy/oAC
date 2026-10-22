add_library(oac_core INTERFACE)
target_include_directories(oac_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
# core/crt.h: the C runtime's math from third_party/musl.
target_link_libraries(oac_core INTERFACE oac_flags oac_fp oac_musl)
