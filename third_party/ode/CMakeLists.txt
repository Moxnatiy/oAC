# ODE 0.13.1 (odedevs/ode tag 0.13.1, commit 8d855267385a1df061edff19e66aabffacc2259f),
# built the way acs.exe's ode_single.lib was. Not part of upstream: this file
# is OpenAsetto's.
#
# The configuration is read off acs.exe itself — dGetConfiguration's string,
# printed in log.txt and present in the binary:
#   ODE ODE_EXT_no_debug ODE_EXT_trimesh ODE_EXT_opcode ODE_OPC_16bit_indices
#   ODE_OPC_new_collider ODE_EXT_mt_collisions ODE_EXT_threading ODE_single_precision
# and the version from a source path the binary keeps:
#   d:\dev\dev_pc_master_race\ode-0.13.1\ode\src\threading_fake_sync.h
# Each token maps to one define in ode/src/ode.cpp's extension list:
#   ODE_EXT_no_debug        dNODEBUG
#   ODE_EXT_trimesh/opcode  dTRIMESH_ENABLED 1, dTRIMESH_OPCODE 1
#   ODE_OPC_16bit_indices   dTRIMESH_16BIT_INDICES 1
#   ODE_OPC_new_collider    dTRIMESH_OPCODE_USE_OLD_TRIMESH_TRIMESH_COLLIDER 0
#   ODE_EXT_mt_collisions   dTLS_ENABLED 1 (needs dOU_ENABLED, dATOMICS_ENABLED)
#   ODE_EXT_threading       threading interface on; ODE_THR_builtin_impl absent,
#                           so dBUILTIN_THREADING_IMPL_ENABLED stays off
#   ODE_single_precision    dSINGLE
# (premake4: --with-ou --16bit-indices, single precision, release.)

set(ODE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
set(ODE_GEN ${CMAKE_CURRENT_BINARY_DIR}/generated)

# config.h is made the way build/premake4.lua makes it: config-default.h with
# the substitutions of `--with-ou --16bit-indices`.
file(READ ${ODE_DIR}/build/config-default.h ODE_CONFIG)
foreach(pair
    "/* #define dOU_ENABLED 1 */|#define dOU_ENABLED 1"
    "/* #define dATOMICS_ENABLED 1 */|#define dATOMICS_ENABLED 1"
    "/* #define dTLS_ENABLED 1 */|#define dTLS_ENABLED 1"
    "#define dTRIMESH_16BIT_INDICES 0|#define dTRIMESH_16BIT_INDICES 1")
  string(REPLACE "|" ";" parts "${pair}")
  list(GET parts 0 from)
  list(GET parts 1 to)
  string(FIND "${ODE_CONFIG}" "${from}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "ODE config-default.h has no '${from}'")
  endif()
  string(REPLACE "${from}" "${to}" ODE_CONFIG "${ODE_CONFIG}")
endforeach()
file(WRITE ${ODE_GEN}/config.h "${ODE_CONFIG}")
file(WRITE ${ODE_GEN}/ode/precision.h "#ifndef _ODE_PRECISION_H_\n#define _ODE_PRECISION_H_\n#ifndef dSINGLE\n#define dSINGLE\n#endif\n#endif\n")
file(WRITE ${ODE_GEN}/ode/version.h "#ifndef _ODE_VERSION_H_\n#define _ODE_VERSION_H_\n#define dODE_VERSION \"0.13.1\"\n#endif\n")

file(GLOB ODE_SOURCES
  ${ODE_DIR}/ode/src/*.cpp
  ${ODE_DIR}/ode/src/*.c
  ${ODE_DIR}/ode/src/joints/*.cpp
  ${ODE_DIR}/OPCODE/*.cpp
  ${ODE_DIR}/OPCODE/Ice/*.cpp
  ${ODE_DIR}/ou/src/ou/*.cpp)
# Not in this configuration: libccd and GIMPACT colliders; collision_std.cpp
# is excluded by premake4.lua itself.
list(FILTER ODE_SOURCES EXCLUDE REGEX "collision_libccd\\.cpp$|collision_trimesh_gimpact\\.cpp$|collision_std\\.cpp$|OPCODE/StdAfx\\.cpp$")

add_library(oac_ode STATIC ${ODE_SOURCES})
target_include_directories(oac_ode
  PUBLIC ${ODE_GEN} ${ODE_DIR}/include
  PRIVATE ${ODE_GEN} ${ODE_DIR}/ode/src ${ODE_DIR}/ode/src/joints ${ODE_DIR}/OPCODE ${ODE_DIR}/OPCODE/Ice ${ODE_DIR}/ou/include)
# dTriIndex (include/ode/common.h) depends on dTRIMESH_16BIT_INDICES, which only
# the generated config.h defines, and OPCODE's sources never include config.h:
# without these on the command line OPCODE reads 32-bit indices while ODE's
# trimesh code hands it 16-bit ones. Public, so every TU sees one dTriIndex.
target_compile_definitions(oac_ode
  PUBLIC dSINGLE ODE_LIB dTRIMESH_ENABLED=1 dTRIMESH_OPCODE=1 dTRIMESH_16BIT_INDICES=1
  PRIVATE dNODEBUG NDEBUG _OU_NAMESPACE=odeou _USE_MATH_DEFINES)
# Upstream code: no warnings from us, the same floating-point rules as ours
# (rule 14 — no FMA contraction, no fast-math).
target_link_libraries(oac_ode PRIVATE oac_fp)
# dSin, dCos, dAcos, dAtan2 are msvcr120's (include/ode/common.h): src/core's
# oac_crt and third_party/musl.
target_link_libraries(oac_ode PUBLIC oac_crt oac_musl)
# _dLDLTRemove's RCPPS (ode/src/matrix.cpp): src/core's oac_sse.
target_link_libraries(oac_ode PUBLIC oac_sse)
if(APPLE)
  # ode/src/timer.cpp's macOS branch uses Microseconds() from CoreServices.
  target_link_libraries(oac_ode PUBLIC "-framework CoreServices")
endif()
if(MSVC)
  target_compile_options(oac_ode PRIVATE /w)
else()
  target_compile_options(oac_ode PRIVATE -w)
  set_target_properties(oac_ode PROPERTIES CXX_STANDARD 11 CXX_EXTENSIONS ON)
endif()
