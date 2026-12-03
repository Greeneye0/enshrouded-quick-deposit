#pragma once
#include "../../common/input_binds.h"

// Where Quick Deposit's keys and controller chords act (the owner's rule, 2026-11-29: a mod key acts
// only where it belongs, and is kept from the game only where it acts):
//   the deposit hotkey  playing (the play screen: not a menu, the map or the inventory), nothing being
//                       typed (the game's chat or a text field, another mod's text box), inside a base
//   the keep key        the screens that show its hint (hints::KeepScreen: the inventory and an open
//                       chest), nothing being typed
// A chord's buttons (Pad:LB+A: the A) are kept from the game in that place only, until they come up.
namespace place {

// Finds the game's UI screen field and its text-edit flag, and installs the controller filter
// (through the Greeneye Loader only). Call before the game's code runs.
void Init();

// The bindings whose chords the controller filter keeps from the game.
void SetBindings(const greeneye::input::Binding& hotkey, const greeneye::input::Binding& keep);

// Once per UI frame, on the game thread: gameClient as client.cpp knows it, inBase where the
// player stands now.
void Update(void* gameClient, bool inBase);

// True while one of the game's own text fields (the chat, a chest's name) is being typed in, or a
// mod's text box has the keyboard. Game thread.
bool Typing();

// The places, as of the last UI frame (false once no frame came for 250 ms). Any thread.
bool DepositKeys();
bool KeepKeys();

} // namespace place
