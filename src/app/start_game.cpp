#include "start_game.h"

namespace oac::app {

void startGame(CarSetupState car0SetupState, CameraFade& cameraManager, RaceManager& raceManager, EscMenu& escMenu,
               const void* sim, StartGameCalls calls) {
    if (car0SetupState != CarSetupState::Legal) return;
    cameraManager.registerToFadeInEvent(
        [&raceManager, &escMenu, calls](bool) {
            escMenu.showLeaderboard = true;
            raceManager.startRace(10000.0f);
            escMenu.setVisible(false);
            if (calls.unlockCar0) calls.unlockCar0();
            if (!escMenu.driveMenuPressed) {
                escMenu.driveMenuPressed = true;
                if (calls.loadPreviousSessionUserCamera) calls.loadPreviousSessionUserCamera();
            }
        },
        sim);
    cameraManager.fadeIn({FadeMode::Color, 0.0f, escMenu.fadeTime, sim});
}

} // namespace oac::app
