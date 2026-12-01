// ksGame's object tree (src/ksgame, docs/functions/ksGame.md): the order of
// Game's walks, the inactive subtree, appends during a walk, the lookups and
// the deletion order.

#include "check.h"

#include "ksgame/game.h"

#include <string>

using namespace oac;

namespace {
std::string g_log;

struct Logged : ksgame::GameObject {
    char id;
    Logged(char c, ksgame::Game* g) : GameObject(ks::wstring(1, static_cast<char16_t>(c)), g), id(c) {}
    ~Logged() override { g_log += std::string("~") + id; }
    void update(float) override { g_log += std::string("u") + id; }
    void render(float) override { g_log += std::string("r") + id; }
    void renderHUD(float) override { g_log += std::string("h") + id; }
    void renderAudio(float) override { g_log += std::string("a") + id; }
    void shutdown() override { g_log += std::string("s") + id; }
};

struct Other : Logged {
    using Logged::Logged;
};

// Appends a child to its parent on its first update.
struct Spawner : Logged {
    bool spawned = false;
    using Logged::Logged;
    void update(float dt) override {
        Logged::update(dt);
        if (!spawned) {
            spawned = true;
            parent->addGameObject(new Logged('N', game));
        }
    }
};
} // namespace

int main() {
    {
        ksgame::Game game;
        CHECK(game.root->name == u"ROOT" && game.root->isActive && game.root->getParent() == nullptr);
        // ROOT ─ A ─ C
        //      │   └ D
        //      └ B
        auto* a = game.root->addGameObject(new Logged('A', &game));
        auto* b = game.root->addGameObject(new Other('B', &game));
        auto* c = a->addGameObject(new Logged('C', &game));
        a->addGameObject(new Other('D', &game));
        CHECK(a->getParent() == game.root && c->getParent() == a);

        // Pre-order: the object, then its children in order.
        g_log.clear();
        game.update(game.root, 0.1f);
        CHECK(g_log == "uAuCuDuB");
        g_log.clear();
        game.render(game.root, 0.1f);
        game.renderHUD(game.root, 0.1f);
        game.renderAudio(game.root, 0.1f);
        CHECK(g_log == "rArCrDrBhAhChDhBaAaCaDaB");

        // An inactive object hides its subtree; shutdown ignores isActive and
        // goes children first.
        a->isActive = false;
        g_log.clear();
        game.update(game.root, 0.1f);
        CHECK(g_log == "uB");
        g_log.clear();
        game.shutdownObject(game.root);
        CHECK(g_log == "sCsDsAsB");
        a->isActive = true;

        // The lookups: direct children only, the first match.
        CHECK(game.root->getGameObject<Other>() == b);
        CHECK(game.root->getGameObjects<Logged>().size() == 2);
        CHECK(a->getGameObjects<Other>().size() == 1);
        CHECK(game.root->getGameObject(u"C") == nullptr);
        CHECK(a->getGameObject(u"C") == c);

        // A child appended during the walk is visited in the same walk.
        auto* s = b->addGameObject(new Spawner('S', &game));
        g_log.clear();
        game.update(game.root, 0.1f);
        CHECK(g_log == "uAuCuDuBuSuN");
        CHECK(b->gameObjects.size() == 2 && s->getParent() == b);

        // Game's destructor: deleteGameObjectRec — the last child first,
        // each subtree before its root.
        g_log.clear();
    }
    CHECK(g_log == "~N~S~B~D~C~A");

    // ~GameObject alone deletes its children, the last first.
    {
        ksgame::Game game;
        auto* p = new Logged('P', &game);
        p->addGameObject(new Logged('X', &game));
        p->addGameObject(new Logged('Y', &game));
        g_log.clear();
        delete p;
        CHECK(g_log == "~P~Y~X");
    }
    return CHECK_RESULT();
}
