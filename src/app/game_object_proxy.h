#pragma once
// A stand-in node of the GameObject tree for an object of ours that is not
// a ksgame::GameObject itself yet: it carries the original's name and place
// in the tree (docs/functions/ksGame.md, "What the tree holds"), and its
// update runs that object's update as ported. Game's walk gives the order
// and isActive; the object itself stays owned where it is (the Sim's
// members), the proxy by the tree. docs/not-ported.md, "ksGame".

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

private:
    std::function<void(float)> onUpdate_;
};

} // namespace oac::app
