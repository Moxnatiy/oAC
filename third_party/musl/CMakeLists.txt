# musl 1.2.5's src/math (MIT, COPYRIGHT), the functions OpenAsetto needs.
# Not part of upstream: this file is OpenAsetto's.
#
# Why: the original is measured in the CrossOver bottle, where acs.exe's
# MSVCR120.dll import resolves to Wine's builtin msvcr120, whose math comes
# from musl (the reference, decided by the maintainer 2026-10-22). Which
# functions match it bit for bit is measured with tools/crt_probe and listed
# in OPENASETTO_CHANGES.md.
#
# Built as Wine builds it for x86-64: scalar, no FMA contraction (oac_fp).
# Every public name is prefixed oac_musl_ (shim/oac_musl_prefix.h); the
# physics calls them through src/core's core/crt.h.
file(GLOB OAC_MUSL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/math/*.c)
add_library(oac_musl STATIC ${OAC_MUSL_SOURCES})
target_include_directories(oac_musl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/shim ${CMAKE_CURRENT_SOURCE_DIR}/src/internal)
set_target_properties(oac_musl PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)
target_link_libraries(oac_musl PRIVATE oac_fp)
if(MSVC)
  target_compile_options(oac_musl PRIVATE /FI${CMAKE_CURRENT_SOURCE_DIR}/shim/oac_musl_prefix.h)
else()
  target_compile_options(oac_musl PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/shim/oac_musl_prefix.h -fno-builtin -w)
endif()
