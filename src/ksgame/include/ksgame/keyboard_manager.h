#pragma once

// KeyboardManager.obj (ksGame): the window's key events handed to the
// listeners (docs/functions/ksGame.md "KeyboardManager"). Layouts from
// acs.pdb.

#include <vector>

namespace oac::ksgame {

// OnKeyEvent (0x4): keyCode. OnKeyCharEvent (0x4): key.
struct OnKeyEvent {
    unsigned int keyCode = 0;
};
struct OnKeyCharEvent {
    unsigned int key = 0;
};

// IKeyEventListener (0x8): onKeyDown (vtable +0x0), onKeyChar (+0x8). The
// virtual destructor is ours (the original's interface has none).
class IKeyEventListener {
public:
    virtual ~IKeyEventListener() = default;
    virtual void onKeyDown(const OnKeyEvent& e) = 0;
    virtual void onKeyChar(unsigned int key) = 0;
};

// KeyboardManager (0x30): vtable, renderWindow (0x8), listeners (0x10),
// focusListener (0x28).
class KeyboardManager {
public:
    // KeyboardManager(RenderWindow&) (0x140243200): no listeners, no focus;
    // registerEventHandlers (0x140243f10) adds two lambdas to the window's
    // evOnKeyDown and evOnKeyChar, which call onKeyDownEvent and
    // onKeyPressEvent. Ours: the window is not a RenderWindow — whoever
    // owns the window calls the two directly (docs/not-ported.md).
    KeyboardManager() = default;
    virtual ~KeyboardManager() = default; // 0x140243250: the vector freed

    // onKeyDownEvent (0x140243b20): the focus listener's onKeyDown first,
    // then every listener's, in order — their count taken before the loop
    // (a listener added meanwhile is not called this time). The focus
    // listener, when also a listener, is called twice.
    void onKeyDownEvent(const OnKeyEvent& e);
    // onKeyPressEvent (0x140243ba0): the same with onKeyChar(e.key).
    void onKeyPressEvent(const OnKeyCharEvent& e);
    // addGodListener (0x140243960): push_back.
    void addGodListener(IKeyEventListener* l) { listeners.push_back(l); }
    // getFocus (0x1402cedb0): focusListener = l.
    void getFocus(IKeyEventListener* l) { focusListener = l; }
    // releaseFocus (0x140243f90): cleared only when l is the focus.
    void releaseFocus(IKeyEventListener* l) {
        if (l == focusListener) focusListener = nullptr;
    }
    // removeListener, clearListeners: in acs.pdb, no code in the build.

    std::vector<IKeyEventListener*> listeners; // 0x10
    IKeyEventListener* focusListener = nullptr; // 0x28
};

} // namespace oac::ksgame
