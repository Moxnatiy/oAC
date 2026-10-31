# `ksGUI` (the `ksgui` namespace: controls, forms, the taskbar)

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). Decompilation in
`ghidra_projects/decomp/ksgui.c` (every `ksgui::` function), disassembly of
the pieces whose offsets the decompiler hides behind `_padding_` in
`ksgui_core.asm` and `escmenu.asm`. Layouts: `ksgui_types.md` there
(tools/pdb_type.py). Ported as `src/ui` (only what is listed as ported).

## `ksgui::Control` (0x178 bytes)

| offset | field | ctor (0x140244150) |
|---|---|---|
| 0x8 | `name` wstring | the argument |
| 0x28 | `rect` ksRect {left, right, top, bottom} (0x0, 0x4, 0x8, 0xc) | 0, 0, 0, 0 |
| 0x38 | `backColor` vec4f | skin `[CONTROL] BACK` |
| 0x48 | `borderColor` | skin `[CONTROL] BORDER` |
| 0x58 | `foreColor` | skin `[CONTROL] FORE` |
| 0x68 | `highlightTextColor` | 0 |
| 0x78 | `highlight` bool | false |
| 0x7c | `backTextureColor` | (1, 1, 1, 1) |
| 0x90 | `font` shared_ptr<Font> | taken from the GUI, then **reset to null** (render falls back to the GUI's) |
| 0xa0 | `controls` vector<Control*> | empty |
| 0xb8 | `parent` | null |
| 0xc0 | `fontAlign` | `eAlignCenter` |
| 0xc8 | `evClicked` | empty |
| 0xe0 | `tag` void* | null (ESCMenu: the screen a button opens) |
| 0xe8 | `backTexture` | none |
| 0x110 | `drawBorder` | true |
| 0x111 | `drawBackground` | true |
| 0x114 | `repeatInterval` | 0 |
| 0x118 | `fontScale` | 1 |
| 0x120 | `text` | "" |
| 0x140 | `isHighlight` | false |
| 0x148 | `gui` | the argument |
| 0x150 | `visible` | true |
| 0x151 | `isMouseDown` | false |
| 0x154 | `intervalCounter` | 0 |
| 0x158 | `isRepeating` | false |
| 0x15c | `scaleMult` | 1 |
| 0x160 | `controlGLR` | `GraphicsManager::createGLRenderer(graphics, 12)` |
| 0x168 | `rectBase` ksRect | 0, 0, 0, 0 |

Virtuals (acs.pdb): +0x8 `hitTest`, +0x10 `addControl`, +0x18 `render`,
+0x20 `localToWorld`, +0x28 `worldToLocal`, +0x30 `getWorldRect`, +0x38
`setSize`, +0x40 `onVisibleChanged`, +0x48 `isMousePressing`, +0x50..+0x78
the mouse and key handlers, +0x80 `setRepeatInterval`, +0x88 `setText`,
+0x90 `getText`, +0x98/+0xa0 `scaleByMult`.

* **`addControl(c)`** (0x140244690): `controls.push_back(c)`, `c->parent =
  this`.
* **`setVisible(v)`** (0x1402451a0): when it changes, `visible = v` then
  `onVisibleChanged(v)` (+0x40).
* **`setPosition(x, y)`** (0x1402450a0): keeps the size — `right = right −
  left + x`, `bottom = bottom − top + y`, `left = x`, `top = y`; when
  `rectBase.left` and `rectBase.top` are both 0, `rectBase` takes the new
  rect.
* **`setSize(w, h)`** (0x140245120): `right = left + w`, `bottom = top + h`;
  `rectBase` takes the new rect when `rectBase.right == 0 && rectBase.bottom
  == 0`, or when `rectBase.right == rectBase.left && rectBase.top ==
  rectBase.bottom` (the branches at 0x140245148–0x140245173).
* **`getWorldRect(r)`** (0x1402446c0): with a parent, `r.bottom += p.top`,
  `r.top += p.top`, `r.left += p.left`, `r.right += p.left` (in that
  order), then `p->getWorldRect(r)` — every ancestor's left/top added.
* **`localToWorld(v)`** (0x140244770): `(rect.left + v.x, rect.top + v.y)`,
  then the parent's `localToWorld` of that.
* **`render(dt)`** (0x140244b80):
  1. `stepRepeatInterval(dt)`; the font is `font` or else the GUI's;
  2. `w = rect`, `getWorldRect(w)`;
  3. `drawBackground` → a quad (l, t)-(l, b)-(r, b)-(r, t) in `backColor`;
  4. `backTexture` set → textured `quad(l, t, r − l, b − t)` in
     `backTextureColor`;
  5. `drawBorder` → a line strip (l,t) (l,b) (r,b) (r,t) (l,t) in
     `borderColor`;
  6. the font's colour: `highlightTextColor` when `highlight && isHighlight`,
     else `foreColor`; the text at `x` = l (left), r (right), `(r − l) ·
     0.5f + l` (centre; 0x3f000000) — another alignment draws no text — and
     `y` = t, scale `fontScale`;
  7. every visible child's `render(dt)`, in `controls` order.

## `ksgui::ActiveButton` (0x240 bytes; ctor 0x14024b160)

Fields after Control: `textCoord` 0x178 (0, 0); `unselectedColor` 0x180
(0.6, 0.6, 0.6, 1 — 0x3f19999a); `selectedColor` 0x190 (0.741 (0x3f3db8bb),
0, 0, 1); `rollOnColor` 0x1a0 (1, 1, 1, 1); `inactiveColor` 0x1b0 (0.7,
0.7, 0.7, 1 — 0x3f333333); `status` 0x1c0 `eABUnselected`; `blanked`
0x1c4 false; `highlightOnCursorOver` 0x1c5 true; `isActive` 0x1c6 true;
`activeButtonText` 0x1c8 = the name, then ""; `selected` 0x1e8 false;
`usingMultipleTextures` 0x1e9 false; `oldStatus` 0x1ec; `textureOn` 0x1f0,
`textureOff` 0x218. Its own `font` = `Font(eFontProportional, 10
(0x41200000))`; `drawBorder`/`drawBackground` (the word at +0x110) = 0.

* **`setText(t)`** (0x14024baa0, virtual +0x88): `activeButtonText = t`
  (Control's `text` untouched). Its other overrides: `onMouseMove`,
  `onVisibleChanged` (not read).
* **`setMultipleTexture(prefix)`** (0x14024b2f0): when both `prefix_ON.png`
  and `prefix_OFF.png` exist, `usingMultipleTextures = true` and the two
  textures loaded; else `ActiveButton :: COULD NOT FIND :: %S` for each
  missing one and `content/gui/icons/default_icon_OFF.png` / `_ON.png`
  instead (`usingMultipleTextures` stays false).
* **`render(dt)`** (0x14024b510): `Control::render`; the world rect; without
  multiple textures the colour is `inactiveColor` (not `isActive`), else
  `selectedColor` (selected), `unselectedColor` (status unselected),
  `rollOnColor` (roll-over), else unchanged; the texture: with multiple
  textures — colour `inactiveColor` when not active, else (1, 1, 1, 1) and
  `textureOn` when selected or rolled over, `textureOff` otherwise; without
  them, `backTexture` when set (else an untextured quad); `quad(l, t, r − l,
  b − t)`; then the font colour (1, 1, 1, 1), or 0.5 when `blanked`, and
  `activeButtonText` at `((r − l) · 0.5f + l + textCoord.x, t +
  textCoord.y)` with `fontScale` and `fontAlign`.

## `ksgui::GUI` (0x190 bytes; ctor 0x140251ac0)

The ctor: `content/gui/skin.ini` into `skinReader` (+0x28); `font` =
`Font(eFontProportional, 16 (0x41800000))`; `isPointerVisible`,
`allowFormSerialization`, `isActive` true; the `Taskbar`; `cfg/acos.ini`
`[HEADER] VERSION` (default 1) and `DESKTOP_SELECTED` (the virtual desktop,
clamped); `cfg/gameplay.ini [GUI] ALLOW_OVERLAPPING_FORMS`; the rest (the
pointer texture, the form data map) not read yet.

* **`getSkinColor(section, key)`** (0x140253e60): `skinReader.getFloat4(
  section, key)` times 0.003921568859 (1/255, 0x3b808081 in all four lanes
  of 0x1404f3780, one MULPS).
* **`render(dt)`** (0x140254c10) — when `isActive` and no render target —
  and `doRender2D(dt)` (0x1402539d0), the same body: `resetRenderStates`,
  depth off, alpha blend, every visible control's `render(dt)` in order,
  then the taskbar when visible. `Game::onIdle` calls it before the game
  objects' `renderHUD` (docs/functions/acs.md), so the splash screen draws
  over the GUI.

Not read yet: Form, Label, Taskbar, TaskBarIcon, GameScreen, the input
handling (`onMouseDown/Move/Up`, roll-over), ListBox, ScrollBar, Slider,
Spinner, TextBox/TextInput, Graph, PopOver, ProgressBar, MovingBar.
