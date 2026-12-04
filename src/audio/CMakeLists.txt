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
