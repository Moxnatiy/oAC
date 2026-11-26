#pragma once

// What the setup screen does to the player's car when a session loads
// (SetupScreen, SetupTab, SetupTyresManager, ksgui::Spinner — ksGame,
// acs.exe 1.16.4; docs/functions/ksPhysicsAC.md, "The setup at session
// start"). The screen itself is UI; its effect on the physics is that every
// item of the car's data/setup.ini goes through an integer spinner and back,
// and the tyre compound becomes tyres.ini [COMPOUND_DEFAULT] INDEX.

#include "kscommon/ini_reader.h"
#include "physics/setup.h"

namespace oac::physics {

class Tyre;

// eShowClicksType (acs.pdb).
enum class ShowClicks { None = 0, Clicks = 1, Abs = 2 };

// SetupItemDef (acs.pdb, 0x70): the fields that decide the round trip.
struct SetupItemDef {
    SetupItem* connection = nullptr;
    double minValue = 0, maxValue = 0, step = 1;
    ShowClicks showClicksMode = ShowClicks::None;
    int defaultValue = 0;
};

// The spinner SetupTab::addItem (0x140183850) builds for a def: its range and
// its initial value (clamped by Spinner::setValue, 0x14024de60).
struct SpinnerState {
    int minValue = 0, maxValue = 0, step = 1, value = 0;
};
SpinnerState makeSpinner(const SetupItemDef& def);

// The write the spinner's handler queues onto the physics thread
// (0x140183620): the spinner's value back into the item's newValue.
void writeBack(const SetupItemDef& def, int value);

// SetupScreen::SetupScreen → loadINI (0x14017d950) → resetTabsValueToDefault
// (0x14017f950): attaches every item that has a section in setup.ini, sets
// the four tyres to the default compound, and writes every attached item's
// newValue through its spinner. The writes are queued onto the physics
// thread in the original; here they are made at once — on which physics step
// they land is not read yet. The next SetupManager::step applies them.
void applySetupScreenAtSessionStart(SetupManager& setup, const ks::INIReader& setupIni, const ks::INIReader& tyresIni,
                                    Tyre* const tyres[4]);

} // namespace oac::physics
