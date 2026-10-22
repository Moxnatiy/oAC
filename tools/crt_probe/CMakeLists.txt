# crt_cmp: our C runtime's math against msvcr120.dll's (crt_probe.exe, built
# for Windows by build.sh).
add_executable(crt_cmp compare.cpp)
target_link_libraries(crt_cmp PRIVATE oac_flags)
