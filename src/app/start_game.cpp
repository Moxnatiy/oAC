#include "start_game.h"

namespace oac::app {

void startGame(CarSetupState car0SetupState, CameraFade& cameraManager, RaceManager& raceManager, EscMenu& escMenu,
               const void* sim) {
    if (car0SetupState != CarSetupState::Legal) return;
    cameraManager.registerToFadeInEvent(
        [&raceManager, &escMenu](bool) {
            escMenu.showLeaderboard = true;
            raceManager.startRace(10000.0f);
            escMenu.setVisible(false);
            if (!escMenu.driveMenuPressed) escMenu.driveMenuPressed = true;
        },
        sim);
    cameraManager.fadeIn({FadeMode::Color, 0.0f, escMenu.fadeTime, sim});
}

} // namespace oac::app
