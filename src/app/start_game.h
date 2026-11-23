#pragma once

// Sim::startGame (acs.exe 0x14019eb00): the ESC menu's drive button.
// docs/functions/acs.md, "The race session".

#include "camera_fade.h"
#include "esc_menu.h"
#include "race_manager.h"

#include <functional>

namespace oac::app {

// What lambda 86aed2f1 does to car 0 and the camera manager, handed in by
// the caller: `unlockCar0` — car 0's CarAvatar::setControlsLock(false);
// `loadPreviousSessionUserCamera` — ACCameraManager's, on the first drive.
struct StartGameCalls {
    std::function<void()> unlockCar0;
    std::function<void()> loadPreviousSessionUserCamera;
};

// When car 0's physicsState.setupState (CarAvatar +0x268 + 0x7d8) is Legal
// (1): lambda 86aed2f1 (0x140195cf0) registered on the camera manager's
// fade (sender: the Sim) and fadeIn({colour, 0, escMenu.fadeTime}). At the
// fade's dark point the lambda sets escMenu.showLeaderboard, calls
// raceManager.startRace(10000 (0x461c4000)), hides the menu, the free
// camera's intro mode off (not ported), car 0's controls unlocked,
// focusedCarIndex 0 (one car here), evOnDriveMenuPressed (no handler
// ported), and on the first drive driveMenuPressed and
// loadPreviousSessionUserCamera.
void startGame(CarSetupState car0SetupState, CameraFade& cameraManager, RaceManager& raceManager, EscMenu& escMenu,
               const void* sim, StartGameCalls calls = {});

} // namespace oac::app
