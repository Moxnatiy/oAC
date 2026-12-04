# ksgame: the engine's ksGame library — the GameObject tree and Game's walks
# over it (docs/functions/ksGame.md).
add_library(oac_ksgame STATIC
  src/game_object.cpp
  src/game.cpp
  src/localization_manager.cpp
  src/keyboard_manager.cpp
  src/joypad.cpp)
target_include_directories(oac_ksgame PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_ksgame PUBLIC oac_kscommon PRIVATE oac_flags)
