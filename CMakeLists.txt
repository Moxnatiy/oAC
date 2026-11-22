cmake_minimum_required(VERSION 3.24)
project(OpenAsetto VERSION 0.1.0 LANGUAGES C CXX)

# --- Cross-platform: arm64 macOS + x86_64 Windows ---------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)              # no GNU extensions: MSVC has none
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

option(OAC_WERROR "Treat warnings as errors" OFF)
option(OAC_BUILD_TESTS "Build the tests" ON)

add_library(oac_flags INTERFACE)
if(MSVC)
  target_compile_options(oac_flags INTERFACE
    /W4 /permissive- /utf-8 /Zc:__cplusplus /Zc:preprocessor /EHsc)
  target_compile_definitions(oac_flags INTERFACE
    NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
  if(OAC_WERROR)
    target_compile_options(oac_flags INTERFACE /WX)
  endif()
else()
  target_compile_options(oac_flags INTERFACE -Wall -Wextra -Wpedantic)
  if(OAC_WERROR)
    target_compile_options(oac_flags INTERFACE -Werror)
  endif()
endif()

# Floating point is behaviour (CLAUDE.md rule 14): the original is scalar SSE,
# so nothing may be contracted into FMA and nothing may be fast-math. Every
# target links this; the physics in particular.
add_library(oac_fp INTERFACE)
if(MSVC)
  target_compile_options(oac_fp INTERFACE /fp:precise /fp:contract-)
else()
  target_compile_options(oac_fp INTERFACE -ffp-contract=off -fno-fast-math)
endif()

if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
endif()

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(sdl3)

add_subdirectory(third_party/ode)
add_subdirectory(third_party/musl)
add_subdirectory(src/core)
add_subdirectory(src/model)
add_subdirectory(src/config)
add_subdirectory(src/vfs)
add_subdirectory(src/physics)
add_subdirectory(src/telemetry)
add_subdirectory(src/replay)
add_subdirectory(tools/shm_tools)
add_subdirectory(tools/rest_probe)
add_subdirectory(tools/ode_oracle)
add_subdirectory(tools/crt_probe)
add_subdirectory(tools/car_probe)
add_subdirectory(src/kgl)
add_subdirectory(tools/dxbc_msl)
add_subdirectory(tools/kgl_probe)
add_subdirectory(src/render)
add_subdirectory(tools/scene_probe)
add_subdirectory(tools/frustum_oracle)
add_subdirectory(tools/tex_cmp)
add_subdirectory(src/yebis)
add_subdirectory(tools/yebis_probe)
add_subdirectory(src/gfx)
add_subdirectory(src/ui)
add_subdirectory(src/app)
add_subdirectory(tools/kn5_info)
add_subdirectory(tools/acr_info)
add_subdirectory(tools/replay_drive)
add_subdirectory(tools/acd_list)

if(OAC_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
