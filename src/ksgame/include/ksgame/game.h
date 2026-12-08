#pragma once
// Game's object tree (ksGame.lib, Game.obj; acs.pdb class Game, +0x178
// root): the recursive walks Game::onIdle and Game::run make over the
// GameObject tree. The rest of Game (the window, GameTime, the GUI, the
// audio engine, the events) is app/'s for now (docs/functions/acs.md,
// "Game::Game", "Game::run"; docs/not-ported.md, "ksGame").
// docs/functions/ksGame.md, "Game's tree".

#include "ksgame/game_object.h"

namespace oac::audio {
class AudioEngine;
}

namespace oac::ksgame {

class Game {
public:
    // Game::Game (0x140241880) makes the root: new GameObject(L"ROOT", this).
    Game();
    // Game::~Game (0x140241eb0): deleteGameObjectRec(root); then the GUI
    // (vtable +0x10, deleting), the AudioEngine, the GraphicsManager
    // (vtable +0x0, deleting) — those three are the app's, destroyed by
    // main's scope, not here; ksShutdownTimer(); the event vectors
    // (evOnShutdownRequested, evOnEndFrame, evOnBeginFrame, evOnPostUpdate,
    // evOnRenderFinished, evOnPostGui, evOnPreGUI); the JoypadManager's
    // pad, the KeyboardManager, the RenderWindow, the GameTime (members:
    // main's here).
    virtual ~Game();

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    // Game::update / render / renderHUD / renderAudio (0x140243010,
    // 0x140242d50, 0x140242e30, 0x140242dc0): nothing when the object is
    // not active; else its own virtual (+0x08, +0x10, +0x18, +0x20) first,
    // then each child in order, recursively — an inactive object hides its
    // whole subtree.
    void update(GameObject* o, float dt);
    void render(GameObject* o, float dt);
    void renderHUD(GameObject* o, float dt);
    void renderAudio(GameObject* o, float dt);

    // Game::shutdownObject (0x140242fc0): the children first, in order,
    // recursively, then the object's own shutdown (+0x28) — isActive is
    // not looked at.
    void shutdownObject(GameObject* o);

    // Game::deleteGameObjectRec (0x1402426b0): the children deleted first,
    // the last first, recursively; the object's child list then emptied
    // (so its own destructor deletes nothing more) and the object deleted.
    void deleteGameObjectRec(GameObject* o);
    // ~Game's first step, deleteGameObjectRec(root), as a call of its own
    // (ours): main runs it before destroying the AudioEngine, the order
    // ~Game keeps (the tree's objects release their events into a living
    // engine). Root null afterwards; ~Game then deletes nothing.
    void deleteTree();

    // Game::renderHUDOnDemand (0x140242ea0): renderHUD(root, dt).
    void renderHUDOnDemand(float dt) { renderHUD(root, dt); }

    // Game::shutdown (0x140242fb0, virtual +0x8): isClosing = true.
    virtual void shutdown() { isClosing = true; }

    // Game::Game's AudioEngine (null with [SETTINGS] ENABLE_AUDIO=0); owned
    // by main (src/audio).
    audio::AudioEngine* audioEngine = nullptr; // +0x148
    // acs.pdb GameStats (+0x150, 0x28): Game::onIdle's ksGetQPTTime
    // intervals in ms (0x140242730). t0 before Game::update, t1 after it
    // and evOnPostUpdate, t2 after beginScene and Game::render, t3 after
    // GUI::render, renderHUD and evOnPostGui; t4 / t5 around renderAudio
    // and AudioEngine::update. Game::Game zeroes them (0x14024192f).
    struct GameStats {
        double cpuTime = 0.0;         // +0x0: t3 − t0 (0x140242983)
        double updateTime = 0.0;      // +0x8: t1 − t0 (0x140242860)
        double renderHUDTime = 0.0;   // +0x10: t3 − t2 (0x140242991)
        double renderTime = 0.0;      // +0x18: t2 − t1 (0x1402428d8)
        double renderAudioTime = 0.0; // +0x20: (double)(float)(t5 − t4) (0x140242a1a)
    };
    GameStats stats;            // +0x150
    GameObject* root = nullptr; // +0x178
    bool isClosing = false;     // +0x270
};

} // namespace oac::ksgame
