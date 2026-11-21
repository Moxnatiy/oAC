#pragma once

// Sim::startGame (acs.exe 0x14019eb00): the ESC menu's drive button.
// docs/functions/acs.md, "The race session".

#include "camera_fade.h"
#include "esc_menu.h"
#include "race_manager.h"

namespace oac::app {

// When car 0's physicsState.setupState (CarAvatar +0x268 + 0x7d8) is Legal
// (1): lambda 86aed2f1 (0x140195cf0) registered on the camera manager's
// fade (sender: the Sim) and fadeIn({colour, 0, escMenu.fadeTime}). At the
// fade's dark point the lambda sets escMenu.showLeaderboard, calls
// raceManager.startRace(10000 (0x461c4000)), hides the menu, and on the
// first drive sets driveMenuPressed. Not ported: the free camera's intro
// mode off, car 0's controls unlocked, focusedCarIndex 0,
// evOnDriveMenuPressed, loadPreviousSessionUserCamera — no car or camera
// here yet.
void startGame(CarSetupState car0SetupState, CameraFade& cameraManager, RaceManager& raceManager, EscMenu& escMenu,
               const void* sim);

} // namespace oac::app
