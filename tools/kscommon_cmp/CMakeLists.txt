# kscommon_cmp: ksCommon's port against acs.exe's own functions
# (ode_oracle.exe --kscommon in the bottle; the cases' format is
# tools/ode_oracle/kscommon_case.h).
add_executable(kscommon_cmp main.cpp)
target_link_libraries(kscommon_cmp PRIVATE oac_kscommon oac_flags)
target_include_directories(kscommon_cmp PRIVATE ${CMAKE_SOURCE_DIR}/tools/ode_oracle)
