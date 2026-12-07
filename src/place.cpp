// Where Quick Deposit's keys act (place.h).
//
// The play screen: UI client + kUiScreen is 1 while playing (9 the inventory, 21 a chest, 2 the pause
// menu, 4/5 the map). The UI client is the game client + 0x1f0; the field's offset is read from two
// instructions that use it, as Radiance and Find do (0x1cd8 in the 11-04 and 2026-12-01 builds).
// Typing: the game's text editor sets *(G + 0xd0) + 0x303c8 while a field (the chat included) is
// typed in (0x2fe70 before the 2026-12-01 patch), as the map mod and Town Portals read it.
#include <windows.h>
#include <atomic>
#include <cstring>
#include "layout_table.h"
#include "place.h"
#include "hints.h"
#include "keep.h"
#include "log.h"
#include "scan.h"

namespace place {
namespace {

constexpr size_t kUiClient = 0x1f0;    // UI client = game client + this
const uint64_t& kUiScreen = qd_layout::Q.uiScreen; // the UI client's screen byte (layout_table.cpp)
constexpr uint8_t kScreenPlay = 1;
const uint64_t& kTextEdit = qd_layout::Q.textEdit; // UI state + this: a text field is typed in (layout_table.cpp)
constexpr ULONGLONG kStaleMs = 250;

void** g_root = nullptr; // the UI root G
std::atomic<ULONGLONG> g_depositAt{0}, g_keepAt{0};
greeneye::input::SharedBinding g_hotkey, g_keep;

// The game reads the pad through XInput: a chord's action buttons (the A of Pad:LB+A) are kept from
// it while the chord's other buttons are held, in the place the chord acts, and until they come up.
void PadFilter(XINPUT_GAMEPAD& pad, DWORD user)
{
    using namespace greeneye::input;
    static PadHide hide;
    const ULONGLONG now = GetTickCount64();
    const PadState state{pad.wButtons, pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD,
                         pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD};
    uint16_t mask = 0;
    if (now - g_depositAt.load() < kStaleMs)
        mask |= PadHideMask(g_hotkey.Get(), state);
    if (now - g_keepAt.load() < kStaleMs)
        mask |= PadHideMask(g_keep.Get(), state);
    pad.wButtons = hide.Apply(pad.wButtons, user, mask);
}

bool GameTextInput()
{
    void* g = g_root ? *g_root : nullptr;
    uint8_t* owner = g ? *reinterpret_cast<uint8_t**>(static_cast<uint8_t*>(g) + 0xd0) : nullptr;
    return kTextEdit && owner && *reinterpret_cast<void**>(owner) && owner[kTextEdit];
}

} // namespace

void Init()
{
    // The UI client's screen byte, the text field byte and G: the layout table's "keys" feature (layout_table.cpp).
    // Without them the deposit key acts everywhere in the base, as before the screen check.
    if (!qd_layout::Q.keys)
        Log("keys: the UI screen fields were not found in this game version - the deposit key also acts in menus");
    g_root = qd_layout::Q.g;
    if (!g_root)
        Log("keys: the UI root was not found - the game's chat is not seen being typed in");
    if (!greeneye::input::InstallPadFilter(greeneye::Host(), &PadFilter))
        Log("keys: no controller filter (needs the Greeneye Loader) - the game also sees a chord's buttons");
}

void SetBindings(const greeneye::input::Binding& hotkey, const greeneye::input::Binding& keep)
{
    g_hotkey.Set(hotkey);
    g_keep.Set(keep);
}

bool Typing()
{
    return GameTextInput() || greeneye::input::SomeoneTyping();
}

void Update(void* gameClient, bool inBase)
{
    const ULONGLONG now = GetTickCount64();
    const bool focus = greeneye::input::GameHasFocus();
    const bool typing = Typing();
    const auto* ui = gameClient ? static_cast<const uint8_t*>(gameClient) + kUiClient : nullptr;
    const bool playing = ui && (!kUiScreen || ui[kUiScreen] == kScreenPlay); // screen unknown: acts everywhere
    if (focus && !typing && playing && inBase)
        g_depositAt = now;
    if (focus && !typing && hints::KeepScreen())
        g_keepAt = now;
}

bool DepositKeys()
{
    return GetTickCount64() - g_depositAt.load() < kStaleMs;
}

bool KeepKeys()
{
    return GetTickCount64() - g_keepAt.load() < kStaleMs;
}

} // namespace place
