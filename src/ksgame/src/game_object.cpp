#include "ksgame/game_object.h"

#include <utility>

namespace oac::ksgame {

GameObject::GameObject(ks::wstring name_, Game* game_) : game(game_), name(std::move(name_)) {}

GameObject::~GameObject() {
    // GameObject::~GameObject (0x14023fce0): from the vector's end to its
    // begin, each non-null child through its deleting destructor.
    for (std::size_t i = gameObjects.size(); i-- > 0;) delete gameObjects[i];
    gameObjects.clear();
}

// The empty body all five share (0x140017870).
void GameObject::update(float) {}
void GameObject::render(float) {}
void GameObject::renderHUD(float) {}
void GameObject::renderAudio(float) {}
void GameObject::shutdown() {}

GameObject* GameObject::getGameObject(const ks::wstring& wanted) const {
    // GameObject::getGameObject(name) (0x14011f770): the children in order,
    // the first whose name compares equal.
    for (GameObject* g : gameObjects)
        if (g->name == wanted) return g;
    return nullptr;
}

} // namespace oac::ksgame
