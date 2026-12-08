#pragma once
// A stand-in node of the GameObject tree for an object of ours that is not
// a ksgame::GameObject itself yet: it carries the original's name and place
// in the tree (docs/functions/ksGame.md, "What the tree holds"), and its
// update, render and renderHUD run that object's as ported. Game's walks
// give the order and isActive; the object itself stays owned where it is
// (the Sim's members), the proxy by the tree. docs/not-ported.md, "ksGame".

#include "ksgame/game.h"

#include <functional>
#include <utility>

namespace oac::app {

class GameObjectProxy : public ksgame::GameObject {
public:
    // onUpdate empty: the object's update is not ported (or it has none of
    // its own) — the node holds its place.
    GameObjectProxy(ks::wstring name, ksgame::Game* game, std::function<void(float)> onUpdate)
        : GameObject(std::move(name), game), onUpdate_(std::move(onUpdate)) {}

    void update(float dt) override {
        if (onUpdate_) onUpdate_(dt);
    }
    void render(float dt) override {
        if (onRender) onRender(dt);
    }
    void renderHUD(float dt) override {
        if (onRenderHUD) onRenderHUD(dt);
    }
    void shutdown() override {
        if (onShutdown) onShutdown();
    }

    // The object's render / renderHUD as ported; empty: GameObject's empty
    // body (0x140017870), or not ported (the register says which).
    std::function<void(float)> onRender;
    std::function<void(float)> onRenderHUD;
    // The object's shutdown (+0x28) as ported; empty: GameObject's empty
    // body, or not ported.
    std::function<void()> onShutdown;

private:
    std::function<void(float)> onUpdate_;
};

} // namespace oac::app
