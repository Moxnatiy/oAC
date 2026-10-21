# ode_oracle_cmp: ours against acs.exe's ODE on a case (tools/ode_oracle/
# compare.cpp). ode_oracle.exe itself is built for Windows by build.sh.
add_executable(ode_oracle_cmp compare.cpp)
target_link_libraries(ode_oracle_cmp PRIVATE oac_ode oac_flags)
# ODE's internal headers (lcp.h, util.h) for dSolveLCP and its arena.
target_include_directories(ode_oracle_cmp PRIVATE ${CMAKE_SOURCE_DIR}/third_party/ode/ode/src)
# ode_inverse: the extra body wrench that explains a step's difference.
add_executable(ode_inverse inverse.cpp)
target_link_libraries(ode_inverse PRIVATE oac_ode oac_flags)
target_include_directories(ode_inverse PRIVATE ${CMAKE_SOURCE_DIR}/third_party/ode/ode/src)
