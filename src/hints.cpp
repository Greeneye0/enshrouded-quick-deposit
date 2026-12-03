// Key hints in the hint bar (build 1273043).
//
// 140cd5af0 doActionHints(span{entries, count}, options) draws the bar at the bottom of a menu
// screen; screens collect their entries in a list at *(G + 0xd0) + 0x32e30 (16 x 0x48 bytes,
// count byte at +0x480; 0x333e8, 16 x 0x50 and +0x500 since the 2026-12-01 patch) and pass it as the span. Each entry is drawn by
// 140cd5300 doActionHint(entry, params):
//   +0x00 u8 input action: the key glyph comes from its binding record,
//         *(G + 0xd0) + 0x10 + action * 0xc4 + 0xf26c (keyboard: u16 device 1 at +0, u16 HID
//         usage code at +2, a modifier the same way at +0x0c)
//   +0x1a u8 bit 2: shown
//   +0x1b u8: use the text at +0x20 {utf8, length, fnv1a64 hash} (else the action's own name)
// Quick Deposit copies the game's own "Sort Inventory" entry (its action is the one bound to G)
// for its hints, so they look the same, and inserts them right after it. The chest screen has no
// such entry: there another enabled entry is copied and the hints go before the last two. A hint
// whose key differs from its copied action's (keepKey; G on the chest screen) gets it this way:
// while that one entry draws, the action's binding record says that key and controller button
// (common/game_hints.h), and is put back right after. The game picks the record's half for the
// device in use, as for its own hints; a hint with nothing bound on that device is left out. Only in the inventory screen and with a chest open, not in other screens that show
// backpack slots (the equipment slot picker). The text follows the game's language (lang.h).
#include <windows.h>
#include <cstdio>
#include <cstring>
#include "../../common/greeneye.h"
#include "../../common/game_hints.h"
#include "hints.h"
#include "keep.h"
#include "lang.h"
#include "log.h"
#include "scan.h"

namespace hints {
namespace {

struct Span {
    uint8_t* data;
    uint64_t count;
};
using HintsFn = void (*)(Span* span, void* options);
using HintFn = uint64_t (*)(uint8_t* entry, void* params);

HintsFn g_originalHints = nullptr;
HintFn g_originalHint = nullptr;
void** g_root = nullptr;

// The game's hint entry: 0x48 bytes up to the 11-04 build, 0x50 since the 2026-12-01 patch (8 bytes
// inserted at +0x38; the fields used here, below +0x38, stayed). Read from the bar's loop in Init.
constexpr size_t kMaxEntry = 0x80;
size_t kEntry = 0x50;
constexpr int kMaxEntries = 16;
constexpr size_t kUiBindings = 0x10 + 0xf57c; // 0xf26c before the 2026-12-01 patch
constexpr size_t kBinding = 0xc4;
constexpr uint16_t kHidG = 0x0a;

bool g_depositHint = false;
greeneye::input::SharedBinding g_keep;
bool g_keepAllowed = true;
alignas(16) uint8_t g_entries[(kMaxEntries + 2) * kMaxEntry];
// Quick Deposit's hints among g_entries that show another key than their copied action's, while
// the bar draws.
struct Swap {
    uint8_t* entry;
    greeneye::input::Binding binding;
};
Swap g_swaps[2];
int g_swapCount = 0;

struct Text {
    const char* utf8;
    size_t len;
    uint64_t hash;
};

Text MakeText(const char* utf8)
{
    Text t{utf8, strlen(utf8), 0xcbf29ce484222325ull};
    for (size_t i = 0; i < t.len; ++i)
        t.hash = (t.hash ^ static_cast<uint8_t>(utf8[i])) * 0x100000001b3ull;
    return t;
}

// The text in the current language, made again until the language is decided.
const Text& HintText(lang::Str s, Text& cache, bool& final)
{
    if (!final) {
        cache = MakeText(lang::T(s));
        final = lang::Decided();
    }
    return cache;
}

const Text& DepositText()
{
    static Text t;
    static bool final = false;
    return HintText(lang::Str::DepositHint, t, final);
}

const Text& KeepText()
{
    static Text t;
    static bool final = false;
    return HintText(lang::Str::KeepHint, t, final);
}

uint8_t* Ui()
{
    void* g = g_root ? *g_root : nullptr;
    uint8_t* ui = g ? *reinterpret_cast<uint8_t**>(static_cast<uint8_t*>(g) + 0xd0) : nullptr;
    return ui && *reinterpret_cast<void**>(ui) ? ui : nullptr;
}

uint8_t* Binding(uint8_t action)
{
    uint8_t* ui = Ui();
    return ui ? ui + kUiBindings + action * kBinding : nullptr;
}

// The game's "Sort Inventory" entry: an entry shown with the action bound to G alone.
int SortEntry(const Span* span)
{
    for (uint64_t i = 0; i < span->count && i < kMaxEntries; ++i) {
        const uint8_t* e = span->data + i * kEntry;
        const uint8_t* b = Binding(e[0]);
        uint16_t device, key, modifier;
        if (!b || !(e[0x1a] & 4))
            continue;
        memcpy(&device, b, 2);
        memcpy(&key, b + 2, 2);
        memcpy(&modifier, b + 0x0c, 2);
        if (device == 1 && key == kHidG && !modifier)
            return static_cast<int>(i);
    }
    return -1;
}

// Without "Sort Inventory" (the chest screen sorts with small buttons): a shown, enabled entry
// with a keyboard key, to copy.
int TemplateEntry(const Span* span)
{
    for (uint64_t i = 0; i < span->count && i < kMaxEntries; ++i) {
        const uint8_t* e = span->data + i * kEntry;
        const uint8_t* b = Binding(e[0]);
        uint16_t device;
        if (!b || (e[0x1a] & 7) != 7)
            continue;
        memcpy(&device, b, 2);
        if (device == 1)
            return static_cast<int>(i);
    }
    return -1;
}

void SetText(uint8_t* entry, const Text& t)
{
    memcpy(entry + 0x20, &t, sizeof(t));
    entry[0x1b] = 1;
}

#ifdef QD_BRIDGE
char g_lastEntries[2048];

void Describe(const Span* span)
{
    int n = 0;
    for (uint64_t i = 0; i < span->count && i < kMaxEntries + 2; ++i) {
        const uint8_t* e = span->data + i * kEntry;
        Text t;
        memcpy(&t, e + 0x20, sizeof(t));
        char text[64] = "";
        if (e[0x1b] && t.utf8 && t.len < sizeof(text))
            memcpy(text, t.utf8, t.len);
        const uint8_t* b = Binding(e[0]);
        n += _snprintf_s(g_lastEntries + n, sizeof(g_lastEntries) - n, _TRUNCATE,
                         "action %u key %02x flags %02x/%02x text '%s'\n", e[0], b ? b[2] : 0, e[0x1a], e[0x1b], text);
        if (n < 0)
            break;
    }
}
#endif

// When a bar with "Sort Inventory" last drew: the inventory screen is up, and the item card's own
// bar (drawn without it) gets the hints too.
ULONGLONG g_sortDrawnAt = 0;
constexpr ULONGLONG kScreenStaleMs = 250;

void HintsBody(Span* span, void* options)
{
    g_swapCount = 0;
    bool usable = span && span->data && span->count && span->count <= kMaxEntries && keep::BackpackShown();
    int sort = usable ? SortEntry(span) : -1;
    ULONGLONG now = GetTickCount64();
    if (sort >= 0)
        g_sortDrawnAt = now;
    // Backpack slots also show in other screens (the equipment slot picker): only the inventory
    // and an open chest get the hints.
    usable = usable && (now - g_sortDrawnAt <= kScreenStaleMs || keep::ChestShown());
    int copy = sort >= 0 ? sort : usable ? TemplateEntry(span) : -1;
    const bool padInUse = greeneye::hints::PadInUse();
    // An item card's bar (no Sort in it): only for items in your backpack, not the bars or a chest.
    if (sort < 0 && copy >= 0 && !keep::OverBackpackSlot(padInUse))
        copy = -1;
    const greeneye::input::Binding keepBinding = g_keep.Get();
    const bool showKeep = greeneye::hints::ShowsOn(keepBinding, padInUse);
    // The deposit hint: on a controller only beside the game's Sort, whose button it copies
    const bool showDeposit = g_depositHint && (sort >= 0 || !padInUse);
    if (copy < 0 || (!showDeposit && !showKeep)) {
        g_originalHints(span, options);
        return;
    }
    // Right after "Sort Inventory"; without it before the last two (Show Tutorial, Close/Back).
    size_t insert = sort >= 0 ? sort + 1 : span->count >= 3 ? span->count - 2 : span->count;
    size_t before = insert * kEntry;
    size_t after = (span->count - insert) * kEntry;
    const uint8_t* model = span->data + copy * kEntry;
    memcpy(g_entries, span->data, before);
    uint8_t* at = g_entries + before;
    if (showDeposit) {
        memcpy(at, model, kEntry);
        SetText(at, DepositText());
        if (sort < 0)
            g_swaps[g_swapCount++] = {at, greeneye::input::MakeBinding("G")};
        at += kEntry;
    }
    if (showKeep) {
        memcpy(at, model, kEntry);
        SetText(at, KeepText());
        g_swaps[g_swapCount++] = {at, keepBinding};
        at += kEntry;
    }
    memcpy(at, span->data + before, after);
    at += after;
    Span mine{g_entries, static_cast<uint64_t>((at - g_entries) / kEntry)};
#ifdef QD_BRIDGE
    Describe(&mine);
#endif
    g_originalHints(&mine, options);
    g_swapCount = 0;
}

void HintsHook(Span* span, void* options)
{
    greeneye::Lease lease;
    if (!lease) {
        g_originalHints(span, options);
        return;
    }
    HintsBody(span, options);
}

uint64_t HintHook(uint8_t* entry, void* params)
{
    greeneye::Lease lease;
    const Swap* swap = nullptr;
    for (int i = 0; lease && entry && i < g_swapCount; ++i)
        if (g_swaps[i].entry == entry)
            swap = &g_swaps[i];
    uint8_t* b = swap ? Binding(entry[0]) : nullptr;
    if (!b)
        return g_originalHint(entry, params);
    // This hint's copied action shows its key and button for this one entry.
    uint8_t saved[kBinding];
    memcpy(saved, b, kBinding);
    greeneye::hints::WriteRecord(b, swap->binding);
    uint64_t result = g_originalHint(entry, params);
    memcpy(b, saved, kBinding);
    return result;
}

} // namespace

bool KeepScreen()
{
    if (!keep::BackpackShown())
        return false;
    // Without the bar's hook there is no hint to follow: wherever backpack slots draw, as before.
    if (!g_originalHints)
        return true;
    return GetTickCount64() - g_sortDrawnAt <= kScreenStaleMs || keep::ChestShown();
}

void SetKeep(const greeneye::input::Binding& binding)
{
    if (g_keepAllowed)
        g_keep.Set(binding);
}

bool Init(bool depositHint)
{
    g_depositHint = depositHint;
    greeneye::hints::Init(greeneye::Host());
    // The entry size, from doActionHints' loop: inc rsi; add r14, size; cmp rsi, [r12+8].
    if (const uint8_t* step = FindUnique("48 FF C6 49 83 C6 ?? 49 3B 74 24 08"); step && step[6] >= 0x40 &&
                                                                                step[6] <= kMaxEntry && step[6] % 8 == 0)
        kEntry = step[6];
    else {
        Log("hints: the entry size was not found - no key hints");
        return false;
    }
    // doActionHints: mov [rsp+20h], rbx; push rbp, rsi, rdi, r12, r13 (12 bytes)
    auto* bar = FindUnique("48 89 5C 24 20 55 56 57 41 54 41 55 48 8D 6C 24 C9 48 81 EC B0 00 00 00");
    // doActionHint by the code after its prologue (sub rsp; test byte [rcx+1Ah], 4). Since the
    // 2026-12-01 patch: push rbp, rbx, rsi, rdi; lea rbp, [rsp-1F8h] (13 bytes; it was 15 before).
    auto* one = FindFunction("48 81 EC ?? ?? 00 00 F6 41 1A 04");
    g_root = reinterpret_cast<void**>(ResolveRipConsensus("48 8B 05 ?? ?? ?? ?? 48 8B 88 D0 00 00 00", 3, 7));
    if (!bar || !one || !g_root) {
        Log("hints: signatures not found (%p %p %p) - no key hints", bar, one, reinterpret_cast<void*>(g_root));
        return false;
    }
    g_originalHint = static_cast<HintFn>(InstallHook(one, reinterpret_cast<void*>(&HintHook), 13));
    g_originalHints = static_cast<HintsFn>(InstallHook(bar, reinterpret_cast<void*>(&HintsHook), 12));
    if (!g_originalHint) {
        g_keep.Set(greeneye::input::Binding{}); // the hints would show the copied action's key
        g_keepAllowed = false;
        g_depositHint = false;
    }
    if (!g_originalHints) {
        Log("hints: hook install failed - no key hints");
        return false;
    }
    return true;
}

#ifdef QD_BRIDGE
const char* LastEntries()
{
    return g_lastEntries;
}
#endif

} // namespace hints
