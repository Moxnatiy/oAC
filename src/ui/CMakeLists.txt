# ui: the engine's ksgui (controls, forms, the skin) — docs/functions/ksGUI.md.
add_library(oac_ui STATIC src/control.cpp src/active_button.cpp src/gui.cpp)
target_include_directories(oac_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_ui PUBLIC oac_kscommon oac_ksgame oac_flags)
