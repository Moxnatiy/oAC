add_library(oac_core INTERFACE)
target_include_directories(oac_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
# core/crt.h: the C runtime's math — third_party/musl, and msvcrt_math.cpp
# for the functions where msvcr120 differs from musl.
add_library(oac_crt STATIC src/msvcrt_math.cpp src/crt_wcstod.cpp)
target_include_directories(oac_crt PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_crt PRIVATE oac_flags oac_fp oac_musl)
# core/sse_approx.h: RCPPS and RSQRTPS as the bottle computes them.
add_library(oac_sse STATIC src/sse_approx.cpp)
target_include_directories(oac_sse PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_sse PRIVATE oac_flags oac_fp)
# core/xm_inverse.h, core/xm_quat.h: DirectXMath's functions as acs.exe
# has them.
add_library(oac_xm STATIC src/xm_inverse.cpp src/xm_quat.cpp)
target_include_directories(oac_xm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_xm PRIVATE oac_flags oac_fp)
# core/spline.h: kml's Spline and InterpolatingSpline.
add_library(oac_kml STATIC src/spline.cpp)
target_include_directories(oac_kml PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_kml PRIVATE oac_flags oac_fp)
target_link_libraries(oac_core INTERFACE oac_flags oac_fp oac_crt oac_musl oac_sse oac_xm oac_kml)
# core/paths.h, core/log_tee.h: the user's folders, stdout into a log file.
add_library(oac_os STATIC src/paths.cpp src/log_tee.cpp)
target_include_directories(oac_os PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_os PRIVATE oac_flags)
