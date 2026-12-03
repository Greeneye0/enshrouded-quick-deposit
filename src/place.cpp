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
#include "place.h"
#include "hints.h"
#include "keep.h"
#include "log.h"
#include "scan.h"

namespace place {
namespace {

constexpr size_t kUiClient = 0x1f0;    // UI client = game client + this
size_t kUiScreen = 0x1cd8;             // read from the game's code in Init
constexpr uint8_t kScreenPlay = 1;
constexpr size_t kTextEdit = 0x303c8;  // UI owner + this: a text field is typed in
constexpr ULONGLONG kStaleMs = 250;

void** g_root = nullptr; // the UI root G
std::atomic<ULONGLONG> g_depositAt{0}, g_keepAt{0};
greeneye::input::SharedBinding g_hotkey, g_keep;

template <class T> bool Find(T& out, const char* name, const char* pattern)
{
    out = reinterpret_cast<T>(FindUnique(pattern));
    if (!out)
        Log("signature not found: %s", name);
    return out != nullptr;
}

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
    return owner && *reinterpret_cast<void**>(owner) && owner[kTextEdit];
}

} // namespace

void Init()
{
    // cmp byte [rbx + screen], 30h; je; xor r14b, r14b  and  cmp byte [rdi + screen], 1; jne; test r8, r8
    uint8_t* a = nullptr;
    uint8_t* b = nullptr;
    Find(a, "UiScreenA", "80 BB ?? ?? ?? ?? 30 74 ?? 45 32 F6");
    Find(b, "UiScreenB", "80 BF ?? ?? ?? ?? 01 75 ?? 4D 85 C0");
    int32_t da = -1, db = -1;
    if (a)
        memcpy(&da, a + 2, 4);
    if (b)
        memcpy(&db, b + 2, 4);
    if (da > 0 && da == db && da < 0x10000)
        kUiScreen = static_cast<size_t>(da);
    else
        Log("keys: the UI screen field was not read from the game's code (0x%x / 0x%x), using 0x%zx", da, db, kUiScreen);
    g_root = reinterpret_cast<void**>(ResolveRipConsensus("48 8B 05 ?? ?? ?? ?? 48 8B 88 D0 00 00 00", 3, 7));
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
    const bool playing = ui && ui[kUiScreen] == kScreenPlay;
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
