# audio: ksAudioFMOD, Kunos's layer over FMOD Studio (docs/functions/ksAudioFMOD.md).
# FMOD itself is not linked: the user's libraries are opened at run time
# (audio/fmod_api.h); without them the engine is silent.
add_library(oac_audio STATIC
  src/fmod_api.cpp
  src/audio_engine.cpp)
target_include_directories(oac_audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_audio PUBLIC oac_core oac_kscommon PRIVATE oac_flags)
if(UNIX AND NOT APPLE)
  target_link_libraries(oac_audio PRIVATE ${CMAKE_DL_LIBS})
endif()

# FMOD's two example DSP plugins, which acs.exe compiles in and registers
# (AudioEngine::AudioEngine, registerPlugin at lines 0x399 / 0x39a:
# FMODGetDSPDescription_DistanceFilter, _Gain). They are FMOD's code under
# FMOD's licence: built only from the user's own SDK (OAC_FMOD_SDK, the
# "FMOD Programmers API" folder), never copied into the repository. Each is
# a loadable module exporting FMODGetDSPDescription; AudioEngine opens them
# from the --fmod directory (fmod_api.h, exampleDspDescription).
set(OAC_FMOD_SDK "" CACHE PATH "The user's FMOD Engine SDK folder (its api/core/inc and api/core/examples/plugins)")
if(OAC_FMOD_SDK)
  set(_plugins ${OAC_FMOD_SDK}/api/core/examples/plugins)
  if(NOT EXISTS ${_plugins}/fmod_gain.cpp OR NOT EXISTS ${_plugins}/fmod_distance_filter.cpp)
    message(FATAL_ERROR "OAC_FMOD_SDK: ${_plugins} has no fmod_gain.cpp / fmod_distance_filter.cpp")
  endif()
  foreach(_p IN ITEMS fmod_gain fmod_distance_filter)
    add_library(${_p} MODULE ${_plugins}/${_p}.cpp)
    target_include_directories(${_p} PRIVATE ${OAC_FMOD_SDK}/api/core/inc)
    set_target_properties(${_p} PROPERTIES PREFIX ""
      LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/fmod_plugins)
    if(APPLE)
      set_target_properties(${_p} PROPERTIES SUFFIX ".dylib")
    endif()
  endforeach()
endif()
