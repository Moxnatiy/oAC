#pragma once
// GameObject (ksGame.lib, GameObject.obj; acs.pdb class GameObject, 0x58
// bytes): a node of the game's object tree. Every game object of the engine
// derives from it (113 classes call its ctor); Game walks the tree from its
// root once per frame (game.h). docs/functions/ksGame.md, "GameObject".

#include "kscommon/string_utility.h"

#include <cstddef>
#include <vector>

namespace oac::ksgame {

class Game;

class GameObject {
public:
    // GameObject::GameObject(name, game) (0x14023fc30): game and name
    // taken, the children empty, isActive true, parent null.
    GameObject(ks::wstring name, Game* game);
    // GameObject::~GameObject (0x14023fce0): every child deleted through
    // its virtual deleting destructor, the last first.
    virtual ~GameObject();

    GameObject(const GameObject&) = delete;
    GameObject& operator=(const GameObject&) = delete;

    // The five virtuals after the destructor (vtable slots +0x8 … +0x28).
    // GameObject's own are one empty function (0x140017870, folded with
    // every other empty void(float) / void() of the binary).
    virtual void update(float dt);      // +0x08
    virtual void render(float dt);      // +0x10
    virtual void renderHUD(float dt);   // +0x18
    virtual void renderAudio(float dt); // +0x20
    virtual void shutdown();            // +0x28

    // GameObject::addGameObject<T> (0x140191cf0, one body for 115
    // instantiations; 0x140191c30 the same for ACOperatingSystem, whose
    // GameObject base is not at offset 0): the child appended to
    // gameObjects, then child->parent = this. Returns the child.
    template <class T>
    T* addGameObject(T* child) {
        GameObject* g = child;
        gameObjects.push_back(g);
        g->parent = this;
        return child;
    }

    // GameObject::getGameObject<T> (e.g. <Sim> 0x14006bfb0, <CarAvatar>
    // 0x1400bf640): the first direct child, in order, that
    // __RTDynamicCast's to T; null when none. Children's children are not
    // searched.
    template <class T>
    T* getGameObject() const {
        for (GameObject* g : gameObjects)
            if (T* t = dynamic_cast<T*>(g)) return t;
        return nullptr;
    }

    // GameObject::getGameObjects<T> (<CarAvatar> 0x1401887a0): every direct
    // child that casts to T, in order.
    template <class T>
    std::vector<T*> getGameObjects() const {
        std::vector<T*> out;
        for (GameObject* g : gameObjects)
            if (T* t = dynamic_cast<T*>(g)) out.push_back(t);
        return out;
    }

    // GameObject::getGameObject(name) (0x14011f770): the first direct child
    // whose name equals name (wstring::compare == 0); null when none.
    GameObject* getGameObject(const ks::wstring& name) const;

    // GameObject::getParent (0x14023fd90).
    GameObject* getParent() const { return parent; }

    // acs.pdb's layout (offsets in the original).
    Game* game;                           // +0x08
    ks::wstring name;                     // +0x10
    bool isActive = true;                 // +0x30
    GameObject* parent = nullptr;         // +0x38
    std::vector<GameObject*> gameObjects; // +0x40, owned: deleted by ~GameObject

    // removeGameObject(GameObject*) and the static findGameObject(name,
    // GameObject*) are declared in acs.pdb but have no code in acs.exe
    // (inlined or never called): not ported.
};

} // namespace oac::ksgame
