add_library(oac_core INTERFACE)
target_include_directories(oac_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
# core/crt.h: the C runtime's math — third_party/musl, and msvcrt_math.cpp
# for the functions where msvcr120 differs from musl.
add_library(oac_crt STATIC src/msvcrt_math.cpp)
target_link_libraries(oac_crt PRIVATE oac_flags oac_fp oac_musl)
target_link_libraries(oac_core INTERFACE oac_flags oac_fp oac_crt oac_musl)
