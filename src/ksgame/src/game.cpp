#include "ksgame/game.h"

#include "kscommon/ks_timer.h"

namespace oac::ksgame {

Game::Game() : root(new GameObject(u"ROOT", this)) {}

Game::~Game() {
    deleteTree();
    ks::ksShutdownTimer();
}

void Game::deleteTree() {
    if (root) deleteGameObjectRec(root);
    root = nullptr;
}

// The four walks read the child vector's end anew on every pass (the
// original's loop compares its pointer with gameObjects' end each time), so
// a child appended during the walk is visited in the same walk. The index
// below does the same; where the original's iterator would be left dangling
// by a reallocation, the index stays valid.

void Game::update(GameObject* o, float dt) {
    if (!o->isActive) return;
    o->update(dt);
    for (std::size_t i = 0; i < o->gameObjects.size(); ++i) update(o->gameObjects[i], dt);
}

void Game::render(GameObject* o, float dt) {
    if (!o->isActive) return;
    o->render(dt);
    for (std::size_t i = 0; i < o->gameObjects.size(); ++i) render(o->gameObjects[i], dt);
}

void Game::renderHUD(GameObject* o, float dt) {
    if (!o->isActive) return;
    o->renderHUD(dt);
    for (std::size_t i = 0; i < o->gameObjects.size(); ++i) renderHUD(o->gameObjects[i], dt);
}

void Game::renderAudio(GameObject* o, float dt) {
    if (!o->isActive) return;
    o->renderAudio(dt);
    for (std::size_t i = 0; i < o->gameObjects.size(); ++i) renderAudio(o->gameObjects[i], dt);
}

void Game::shutdownObject(GameObject* o) {
    for (std::size_t i = 0; i < o->gameObjects.size(); ++i) shutdownObject(o->gameObjects[i]);
    o->shutdown();
}

void Game::deleteGameObjectRec(GameObject* o) {
    for (std::size_t i = o->gameObjects.size(); i-- > 0;) deleteGameObjectRec(o->gameObjects[i]);
    o->gameObjects.clear();
    delete o;
}

} // namespace oac::ksgame
