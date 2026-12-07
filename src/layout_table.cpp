// Quick Deposit's game layout (see layout_table.h). No game state is touched here: only the exe's code and data are
// read, so this file also builds into the offline replay (tools/patchsim/replay).
#include "layout_table.h"
#include <cstdio>
#include <iterator>

namespace qd_layout {

Layout Q{};

namespace {

// ---- deposits ----
constexpr char kLoopBody[] = "48 81 EC ?? ?? 00 00 48 8D 81 ?? ?? 03 00 48 8B F9 48 8B C8";
// UiDispatch by the code after its first 13 bytes (other mods hook them): sub rsp; movzx eax, byte [rdx]; mov rsi, rdx;
// dec eax; mov rdi, rcx
constexpr char kDispatchAfter[] = "48 81 EC ?? ?? 00 00 0F B6 02 48 8B F2 FF C8 48 8B F9";
// app -> UI (+0x358e0 since 12-01, 0x352a0 before) and UI -> the game client (+0x1b8), in one small function
constexpr char kAppUi[] = "48 83 EC 28 48 8B 81 ?? ?? ?? ?? 4C 8B C2 4C 8B C9 48 85 C0 74 ?? 80 78 20 00 74 ?? 4C 8B 90 ?? ?? ?? ?? 4D 85 D2";
constexpr char kAppUi2[] = "8B B7 ?? ?? ?? ?? 48 8B D8 48 89 45 67";
// the game client's and the world's fields (tools/patchcheck/dispsig.py; unique and right in the 11-04, 12-01 and 12-03
// builds; the same as Find's)
constexpr char kWorld1[] = "8B 8F ?? ?? ?? ?? 33 DB 0F 10 72 04", kWorld2[] = "83 B9 ?? ?? ?? ?? 00 8B FA 48 8B D9";
constexpr char kPlayer1[] = "39 BF ?? ?? ?? ?? 75 ?? 4C 39 7C 24 58", kPlayer2[] = "8D 8F ?? ?? ?? ?? E8 ?? ?? ?? ?? 89 43 10";
constexpr char kPos1[] = "11 8F ?? ?? ?? ?? 4D 89 AF ?? ?? ?? ??";
constexpr char kPos2[] = "89 BB ?? ?? ?? ?? 48 89 BB ?? ?? ?? ?? 48 89 BB ?? ?? ?? ?? C7 83 ?? ?? ?? ?? 00 00 80 3F";
constexpr char kPerm1[] = "8D 87 ?? ?? ?? ?? 40 88 7D 88 48 8D 54 24 40 48 89 7D 90 49 8B CD 48 C7 44 24 48 10 00 00 00";
constexpr char kPerm2[] = "8D 97 ?? ?? ?? ?? 49 8B 0C 24 E8 ?? ?? ?? ??";
constexpr char kBases1[] = "89 87 ?? ?? ?? ?? 49 8B 04 24 48 89 44 24 60";
constexpr char kBases2[] = "48 8B ?? ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B ?? 08 E8 ?? ?? ?? ?? 48 8B ?? ?? 3E 00 00";

// UiDispatch's cases, told by what they do (only registers, offsets of the game client and call targets vary):
// transfer: allocates a 0x28-byte event and copies the command's fields into it
constexpr char kEventAlloc28[] = "48 8B 8F ?? ?? ?? 00 E8 ?? ?? ?? ?? 44 0F B7 0D ?? ?? ?? ?? 41 B8 28 00 00 00 8B 15";
constexpr const char* kTransferFields[] = {
    "48 8B 4E 10", "8B 4E 0C",  // +0x10 target slot (with +0x14), +0xc target inventory
    "48 8B 4E 1C", "8B 46 18",  // +0x1c source slot (with +0x20), +0x18 source inventory
    "0F B6 46 24", "0F B7 46 26", // +0x24 type, +0x26 split count
    "80 7E 08 00", "0F B6 46 04", // +0x8 flag on, +0x4 flag index
};
// sort: a 0x10-byte event with the command's +4 (the entity whose inventory it sorts) at +8
constexpr char kEventAlloc10[] = "48 8B 8F ?? ?? ?? 00 E8 ?? ?? ?? ?? 44 0F B7 0D ?? ?? ?? ?? 41 B8 10 00 00 00 8B 15";
constexpr char kSortTail[] = "48 85 C0 0F 84 ?? ?? ?? ?? 48 8B 8F ?? ?? ?? 00 48 89 08 8B 4E 04 89 48 08 E9";
// send chat: "cmp byte [rdi + allowed], 0; jne; cmp byte [rdx + 1], 4" (text chat off: only type 4 goes)
constexpr char kChatCase[] = "80 BF ?? ?? ?? 00 00 75 ?? 80 7A 01 04";
constexpr char kChatAllowed[] = "80 BF ?? ?? ?? ?? 00 75 ?? 80 7A 01 04";

// ---- inventories, items, words ----
constexpr char kViewInitAfter[] = "41 56 41 57 48 83 EC 60 4C 8B 09 48 8B D9";
constexpr char kGetEntityComponent[] = "40 53 48 83 EC 20 48 8B D9 E8 ?? ?? ?? ?? 48 8B C3 48 83 C4 20 5B C3 CC CC CC CC CC CC CC CC CC 4C 8B D1";
constexpr char kGetEntity[] = "40 53 48 83 EC 20 48 8B 01 89 54 24 38 48 8D 54 24 38 48 8B 58 30 48 8D 8B 48 01 00 00 E8 ?? ?? ?? ?? 48 3B 83 58 01 00 00 "
                              "73 ?? 48 8B 8B 88 01 00 00 48 8D 04 C1 48 85 C0 74 ?? 48 8B 00 48 83 C4 20 5B C3 33 C0 48 83 C4 20 5B C3 CC CC CC CC 40 53";
constexpr char kItemLookupAfter[] = "48 8D 54 24 30 E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 8B 00 48 83 C4 28 C3";
constexpr char kLocaAfter[] = "48 8D AC 24 F0 F8 FF FF 48 81 EC 10 08 00 00 4C 8B F1 48 C7 85 F0 00 00 00 40 00 00 00";
// the UI state's loca database (0x33ce8 up to 11-04, 0x34328 since 12-01; dispsig.py)
constexpr char kLocaDb1[] = "89 BB ?? ?? ?? ?? 48 89 BB ?? ?? ?? ?? 48 89 BB ?? ?? ?? ?? 40 88 BB ?? ?? ?? ?? C7 83 ?? ?? ?? ?? FF FF FF FF";
constexpr char kLocaDb2[] = "8B 92 ?? ?? ?? ?? E8 ?? ?? ?? ?? 4C 8B 40 08 4C 8B 08 0F 10 00 48 B8 25 23 22 84 E4 9C F2 CB 4D 85 C0 74 ?? 48 BA B3 01 00 "
                            "00 00 01 00 00 66 0F 1F 44 00 00";

// ---- the character: the client's save manager and where a finished load puts the character's id ----
constexpr char kSaveUse[] = "83 B9 ?? ?? ?? ?? 02 48 8B D9 0F 85 ?? ?? ?? ?? 48 8B 91 ?? ?? ?? ?? 48 8D 8D ?? ?? ?? ?? E8";
constexpr char kSaveFill[] = "0F B7 86 ?? ?? ?? ?? 66 89 86 ?? ?? ?? ?? 8B 45 ?? 0F 11 86 ?? ?? ?? ??";

// ---- the UI: keep marks, silhouettes, hints ----
constexpr char kSlot[] = "48 8B C4 55 41 57 48 8D A8 D8 FD FF FF";
constexpr char kDrawImage[] = "4D 8B 09 45 8B 00 E9 ?? ?? ?? ?? CC";
constexpr char kDrawReal[] = "48 8B 41 08 48 8B 48 50 48 8B 49 18";
constexpr char kNineSlice[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 20 57 48 83 EC 30 48 8B F2";
// the tile code's "mov rcx, [rax+0xc8]" (G -> bundle), as Continue reads it
constexpr char kTile[] = "F3 0F 10 0D ?? ?? ?? ?? 41 B0 01 48 8B 88 C8 00 00 00 0F 10 81 ?? ?? ?? ?? 48 8D 4C 24 ?? 0F 29 44 24 ?? E8";
constexpr char kFocus[] = "48 C7 85 ?? ?? ?? ?? 02 00 00 00 48 8B 88 C8 00 00 00 48 8D 87 ?? ?? ?? ?? 0F 10 81 ?? ?? ?? ?? 48 8D 8D ?? ?? ?? ?? "
                          "48 89 85 ?? ?? ?? ?? 44 89 BD ?? ?? ?? ?? 0F 11 85 ?? ?? ?? ?? E8 ?? ?? ?? ??";
constexpr char kSpatial[] = "48 89 54 24 10 55 57 41 56 48 8D AC 24 00 FE FF FF";
constexpr char kBegin[] = "40 53 48 83 EC 20 48 8B 05 ?? ?? ?? ?? 48 8B D9 45 33 C0";
constexpr char kEnd[] = "48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 60 80 79 20 00";
constexpr char kView1[] = "11 87 ?? ?? ?? ?? 81 F9 D0 02 00 00", kView2[] = "8B 86 ?? ?? ?? ?? 4C 8B B5 ?? ?? ?? ??";
constexpr char kHintStep[] = "48 FF C6 49 83 C6 ?? 49 3B 74 24 08";
constexpr char kHintBar[] = "48 89 5C 24 20 55 56 57 41 54 41 55 48 8D 6C 24 C9 48 81 EC B0 00 00 00";
constexpr char kHintEntryBody[] = "48 81 EC ?? ?? 00 00 F6 41 1A 04";
constexpr char kBindings1[] = "8D 82 ?? ?? ?? ?? 0F 10 00 48 8D 54 24 40", kBindings2[] = "8D 81 ?? ?? ?? ?? 0F 10 00 48 8D 4C 24 20";
// the UI client's screen byte: "cmp byte [rbx + screen], 30h; je; xor r14b, r14b" and "cmp byte [rdi + screen], 1; jne;
// test r8, r8"
// the UI state's "a text field is typed in" byte (0x2fe70 up to 11-04, 0x303c8 since 12-01; dispsig.py)
constexpr char kTextEdit1[] = "8D 83 ?? ?? ?? ?? 0F 10 81 ?? ?? ?? ??", kTextEdit2[] = "8D 81 ?? ?? ?? ?? 48 0F 45 D0 40 38 32";
constexpr char kScreen1[] = "80 BB ?? ?? ?? ?? 30 74 ?? 45 32 F6", kScreen2[] = "80 BF ?? ?? ?? ?? 01 75 ?? 4D 85 C0";

// ---- the glow ----
constexpr char kNext[] = "40 57 48 83 EC 20 4C 8B 01 48 8B FA 8B 41 08 4C 8B C9 49 3B 80 ?? 08 00 00";
constexpr char kSetter[] = "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 48 83 EC 20 33 DB 4D 8B F0 48 8B FA 48 8B F1 48 39 5A 08 76 46 66 66 0F 1F "
                           "84 00 00 00 00 00 48 8B 07 41 B0 01 48 8B CE 8B 14 98 E8 ?? ?? ?? ?? 48 85 C0 74 1D 49 8B 0E 0F B6 14 0B 38 50 78";
constexpr char kInstance[] = "85 D2 74 29 48 8B 81 C8 01 00 00 44 8B C2 41 81 E0 FF FF FF 00 C1 EA 18";
// mov edx, [rbx + 60h]; call converter: group 6's palette entry, in both palette functions
constexpr char kPalette0[] = "8B 53 60 E8 ?? ?? ?? ?? 0F 10 18 48 8D 4C 24 70";
constexpr char kPalette1[] = "8B 53 60 E8 ?? ?? ?? ?? 0F 28 C6 48 8D 8D ?? ?? ?? ?? 0F 28 CE 0F 28 D6";

// ---- the host side ----
// PerChest: mov [rsp+18h], rbx; mov [rsp+8], rcx; push rbp; push rsi ...
constexpr char kPerChest[] = "48 89 5C 24 18 48 89 4C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 20 FE FF FF 48 81 EC E0 02 00 00 48 8B 72 18";
constexpr char kReceive[] = "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 D8 F6 FF FF 48 81 EC 28 0A 00 00 4C 8B E9";
constexpr char kReceiveOld[] = "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 98 F9 FF FF 48 81 EC 68 07 00 00 4C 8B F9";
// mov byte [rbp+7404h], r13b; call Collect; mov rdi, [rbp+100h]
constexpr char kCollect[] = "44 88 AD 04 74 00 00 E8 ?? ?? ?? ?? 48 8B BD 00 01 00 00";
// lea rcx, [rsp+30h]; call AreaDeposit; lea rcx, [rbp+1B0h]; cmp [rsp+30h], r13b
constexpr char kAreaCall[] = "48 8D 4C 24 30 E8 ?? ?? ?? ?? 48 8D 8D B0 01 00 00 44 38 6C 24 30";
// mov edx, ebx; mov rcx, r15; call Entity; test rax, rax; jz ...; mov r8, [rbp+78h]
constexpr char kProp[] = "8B D3 49 8B CF E8 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 4C 8B 45";
// movzx r9d, bx; mov edx, AcceptOfferedInteractionEvent; mov r8d, 18h; mov rcx, rax; call AllocEvent; mov rbx, rax ...
constexpr char kStationSite[] = "44 0F B7 CB BA B2 04 E4 82 41 B8 18 00 00 00 48 8B C8 E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 74 ?? 48 8D 55 77";
// AllocEvent: sub rsp, 28h; mov r11, rcx; cmp r8d, 100h
constexpr char kAllocEvent[] = "48 83 EC 28 4C 8B D9 41 81 F8 00 01 00 00";

// G: every "mov rax, [rip+d]; mov rcx, [rax+0xd0]" loads the same pointer (two at least).
void** FindG(const layout::Table& t)
{
    uint8_t* text = nullptr;
    size_t size = 0;
    if (!t.Section(".text", text, size)) return nullptr;
    std::vector<uint8_t> code(size);
    t.Src().read(text, code.data(), size);
    static const uint8_t kTail[] = {0x48, 0x8B, 0x88, 0xD0, 0x00, 0x00, 0x00};
    uint8_t* found = nullptr;
    int matches = 0;
    for (size_t i = 0; i + 14 <= code.size(); ++i) {
        if (code[i] != 0x48 || code[i + 1] != 0x8B || code[i + 2] != 0x05 || memcmp(&code[i + 7], kTail, sizeof(kTail)) != 0) continue;
        int32_t disp;
        memcpy(&disp, &code[i + 3], 4);
        uint8_t* target = text + i + 7 + disp;
        if (found && target != found) return nullptr;
        found = target;
        ++matches;
    }
    return matches >= 2 ? reinterpret_cast<void**>(found) : nullptr;
}

// The function holding the code a body pattern matches (its start from the exe's function table).
uint8_t* FunctionHolding(layout::Table& t, const char* name, const char* features, const char* pattern)
{
    const auto& s = t.Src();
    uint8_t* body = s.find ? s.find(pattern) : nullptr;
    uint8_t* fn = body ? t.FunctionOf(body) : nullptr;
    t.Derived(name, features, fn ? int64_t(fn - s.base) : -1, body ? "no function entry" : "signature not found");
    return fn;
}

// The function the "call rel32" at fn + at goes to (a fixed place in a found function: a changed function loses it).
uint8_t* CallAt(layout::Table& t, const char* name, const char* features, uint8_t* fn, size_t at)
{
    uint8_t* target = fn ? t.CallTarget(fn + at) : nullptr;
    t.Derived(name, features, target ? int64_t(target - t.Src().base) : -1, fn ? "no call there" : "function not found");
    return target;
}

// UiDispatch's jump table: "dec eax; mov rdi, rcx; cmp eax, last; ja; ... movzx eax, byte [rcx+rax+bytes]; mov r8d,
// [rcx+rax*4+targets]". Each command number's case code, or nothing when the dispatcher has another shape.
struct Cases {
    uint32_t last = 0;
    int32_t bytes = 0, targets = 0;
    uint8_t* Case(const layout::Table& t, uint32_t id) const // id 1..last+1
    {
        const auto& s = t.Src();
        if (!id || id - 1 > last) return nullptr;
        uint8_t entry = 0;
        s.read(s.base + bytes + (id - 1), &entry, 1);
        int32_t target = 0;
        s.read(s.base + targets + 4 * size_t(entry), &target, 4);
        return target > 0 && uint64_t(target) + 0x100 < s.size ? s.base + target : nullptr;
    }
};

bool ReadCases(const layout::Table& t, uint8_t* dispatch, Cases& out)
{
    if (!dispatch) return false;
    const auto& s = t.Src();
    uint8_t head[0x60]{};
    s.read(dispatch, head, sizeof(head));
    // the 20-byte frame, then movzx eax, byte [rdx]; mov rsi, rdx; dec eax; mov rdi, rcx; cmp eax, imm32
    if (head[0x1a] != 0xFF || head[0x1b] != 0xC8 || head[0x1c] != 0x48 || head[0x1d] != 0x8B || head[0x1e] != 0xF9 || head[0x1f] != 0x3D)
        return false;
    memcpy(&out.last, head + 0x20, 4);
    for (size_t i = 0x25; i + 8 <= sizeof(head); ++i) {
        if (!out.bytes && head[i] == 0x0F && head[i + 1] == 0xB6 && head[i + 2] == 0x84) memcpy(&out.bytes, head + i + 4, 4);
        if (!out.targets && head[i] == 0x8B && head[i + 1] == 0x84 && (head[i - 1] & 0xF0) == 0x40) memcpy(&out.targets, head + i + 3, 4);
    }
    return out.last > 0 && out.last < 0x200 && out.bytes > 0 && out.targets > 0 && uint64_t(out.bytes) + out.last < s.size;
}

// The one command number whose case does what match says, or -1 (none, or several).
template <class Match> int CommandWith(layout::Table& t, const Cases& cases, Match match)
{
    int hit = -1, hits = 0;
    for (uint32_t id = 1; id <= cases.last + 1; ++id)
        if (uint8_t* c = cases.Case(t, id); c && match(c)) hit = int(id), ++hits;
    return hits == 1 ? hit : -1;
}

bool StartsWith(layout::Table& t, uint8_t* code, const char* pattern)
{
    return t.CountIn(code, layout::Table::PatternLength(pattern), pattern) == 1;
}

bool Contains(layout::Table& t, uint8_t* code, size_t span, const char* pattern)
{
    return t.CountIn(code, span, pattern) >= 1;
}

void ResolveHost(layout::Table& t)
{
    t.Declare("host", "Quick Stack Stations leave the items players keep (where this game hosts)");
    t.Declare("wholeBase", "a station deposits into the whole base at once");
    Q.perChest = t.Function("fn.PerChest", "host", kPerChest);
    Q.receive = t.FunctionAny("fn.Receive", "host", {kReceive, kReceiveOld}); // (the second: an older build's frame)
    Q.hostWorld = CallAt(t, "fn.PerChest.world", "host", Q.perChest, 0x3a);
    Q.hostLookup = CallAt(t, "fn.PerChest.lookup", "host", Q.perChest, 0x4d);
    Q.hostPageList = CallAt(t, "fn.PerChest.pageList", "host", Q.perChest, 0xcf);
    t.Fixed("host.sessions", "host", 0x1e0, "session player slots at +0x1e0, 0x148 each (+0x18 entity, +0x48 account); "
                                            "system context +0x18 view, +0x48/+0x50 storages");
    t.Fixed("host.areaDeposit", "wholeBase", 0x64, "AreaDepositEvent records: hash 0xbe053f84, payload at +0x64 + offset; result "
                                                   "{u8 error, u32, u32 count}");

    Q.collect = t.Function("host.collectCall", "wholeBase", kCollect);
    Q.areaCall = t.Function("host.areaDepositCall", "wholeBase", kAreaCall);
    Q.area = Q.areaCall ? t.CallTarget(Q.areaCall + 5) : nullptr;
    t.Derived("fn.AreaDeposit", "wholeBase", Q.area ? int64_t(Q.area - t.Src().base) : -1, "no call there");
    Q.prop = t.Function("host.propLookupCall", "wholeBase", kProp);
    Q.current = CallAt(t, "fn.CurrentProp", "wholeBase", Q.prop, 0x66);
    Q.entity = CallAt(t, "fn.AreaDeposit.entity", "wholeBase", Q.area, 0x3f);
    Q.flag = CallAt(t, "fn.AreaDeposit.flag", "wholeBase", Q.area, 0x48f);
    Q.component = CallAt(t, "fn.AreaDeposit.component", "wholeBase", Q.area, 0x4ab);
    t.Check("fn.AreaDeposit.entity", Q.entity && t.CallTarget(Q.area + 0x477) == Q.entity, "AreaDeposit's second entity call is elsewhere");
    t.Check("fn.AreaDeposit.entity", Q.entity && Q.prop && t.CallTarget(Q.prop + 5) == Q.entity, "the prop lookup calls another function");
}

void Finish(layout::Table& t)
{
    Q.deposit = t.On("deposit");
    t.Requires("sort", "deposit");
    Q.sort = t.On("sort");
    Q.inventory = t.On("inventory");
    Q.words = t.On("words");
    Q.chat = t.On("chat");
    Q.character = t.On("character");
    Q.keep = t.On("keep");
    Q.glow = t.On("glow");
    Q.silhouette = t.On("silhouette");
    Q.hints = t.On("hints");
    Q.keys = t.On("keys");
    Q.host = t.On("host");
    t.Requires("wholeBase", "host");
    Q.wholeBase = t.On("wholeBase");
    Q.stations = t.On("stations");
    Q.events = t.On("events");
}

} // namespace

void ResolveServer(layout::Table& t)
{
    t.Declare("chat", "the hidden chat lines between Quick Deposit and the host");
    t.Function("fn.ChatAppend", "chat", "40 55 56 41 54 41 55 41 57 48 83 EC 30 49 8B 41 08 33 ED"); // the server reads lines only
    ResolveHost(t);
    Finish(t);
}

void ResolveClient(layout::Table& t)
{
    t.Declare("deposit", "Quick Deposit (G twice, the deposit key)");
    t.Declare("sort", "G twice in your inventory");
    t.Declare("inventory", "reading your backpack and the chests");
    t.Declare("words", "item names as the game shows them");
    t.Declare("chat", "the hidden chat lines between Quick Deposit and the host");
    t.Declare("character", "which character is played (its kept items)");
    t.Declare("keep", "keep marks on item slots");
    t.Declare("glow", "deposited chests light up");
    t.Declare("silhouette", "deposited chests show through walls");
    t.Declare("hints", "the deposit and keep key hints");
    t.Declare("keys", "the deposit key only while playing");
    t.Declare("stations", "Quick Stack Stations where another game hosts");
    t.Declare("events", "dev: counting the game's events");
    const auto& s = t.Src();

    // ---- deposits ----
    {
        uint8_t* body = t.Function("fn.UiCommandLoop.body", "deposit", kLoopBody);
        Q.loop = body ? t.FunctionOf(body) : nullptr;
        t.Derived("fn.UiCommandLoop", "deposit", Q.loop ? int64_t(Q.loop - s.base) : -1, "the loop's body has no function entry");
    }
    Q.dispatch = t.Function("fn.UiDispatch", "deposit", kDispatchAfter, -13);
    Q.g = FindG(t);
    t.Derived("g.slot", "words,keep,silhouette,hints,keys", Q.g ? int64_t(reinterpret_cast<uint8_t*>(Q.g) - s.base) : -1,
              "the loads of G disagree or were not found");
    Q.appUi = t.Code("app.ui", "deposit", kAppUi, 7, kAppUi2, 2, 0x10000, 0x100000);
    Q.uiGameClient = t.Code1("ui.gameClient", "deposit", kAppUi, 0x1f, 4, 0x10, 0x1000);
    Q.clientWorld = t.Code("client.world", "deposit", kWorld1, 2, kWorld2, 2, 0x10000, 0x1000000);
    Q.clientPlayer = t.Code("client.playerHandle", "deposit", kPlayer1, 2, kPlayer2, 2, 0x10000, 0x1000000);
    Q.worldPlayerPos = t.Code("world.playerPos", "deposit", kPos1, 2, kPos2, 2, 0x100, 0x100000);
    Q.worldPermissions = t.Code("world.permissions", "deposit", kPerm1, 2, kPerm2, 2, 0x100, 0x100000);
    Q.worldBases = t.Code("world.bases", "deposit", kBases1, 2, kBases2, 3, 0x100, 0x100000);
    t.Fixed("world.registry", "deposit", 0x130, "base registry +0x10 permissions (checked against the world's), +0x24 count, +0x30 "
                                                "bases of 0x130: +0x00 magic chests, +0x08 count, +0xf0 min, +0x100 max");

    // ---- the UI commands, numbered by the dispatcher's own cases ----
    Cases cases;
    const bool haveCases = ReadCases(t, Q.dispatch, cases);
    t.Derived("uicmd.cases", "deposit,sort,chat", haveCases ? int64_t(cases.bytes) - 1 : -1, "no dispatcher cases"); // command 0's byte-table entry (patch simulator)
    t.Derived("uicmd.casesLast", "deposit,sort,chat", haveCases ? int64_t(cases.last) + 1 : -1, "no dispatcher cases");
    const char* noCases = Q.dispatch ? "the dispatcher has another shape" : "no dispatcher";
    auto id = [&](const char* name, const char* features, auto match) {
        const int v = haveCases ? CommandWith(t, cases, match) : -1;
        return (t.Byte(name, features, v, haveCases ? "no case or several cases do it" : noCases));
    };
    Q.cmdTransfer = id("uicmd.transfer", "deposit", [&](uint8_t* c) {
        if (!StartsWith(t, c, kEventAlloc28)) return false;
        for (const char* f : kTransferFields)
            if (!Contains(t, c, 0xa0, f)) return false;
        return true;
    });
    // the transfer command's fields: each is one of the bytes the case is told by
    t.Derived("cmd.transfer.fields", "deposit", Q.cmdTransfer ? 0x26 : -1, "pinned by the transfer case's shape");
    Q.cmdSort = id("uicmd.sort", "sort", [&](uint8_t* c) {
        return StartsWith(t, c, kEventAlloc10) && Contains(t, c + 0x1c, 0x40, kSortTail);
    });
    Q.cmdSendChat = id("uicmd.sendChat", "chat", [&](uint8_t* c) { return StartsWith(t, c, kChatCase); });
    {
        // the chat case reads the store at client + x ("mov rdx, [rdi + x]") and the text's u16 length at +0x402
        uint8_t* c = haveCases && Q.cmdSendChat ? cases.Case(t, Q.cmdSendChat) : nullptr;
        Q.clientChat = t.At("client.chat", "chat", c, 0x42, "48 8B 97 ?? ?? 00 00", 3, 4, 0x10, 0x1000);
        t.At("cmd.chat.length", "chat", c, 0x36, "0F B7 92 00 04 00 00", 3, 4, 0x400, 0x400);
    }
    Q.chatAllowed = t.Code1("chat.allowed", "chat", kChatAllowed, 2, 4, 1, 0x800000);
    t.Function("fn.ChatAppend", "chat", "40 55 56 41 54 41 55 41 57 48 83 EC 30 49 8B 41 08 33 ED");
    t.Fixed("chat.clock", "chat", 0xe78, "the time chat lines are stamped with: *(client + 0x18) + 0xe78");

    // ---- inventories and items ----
    Q.viewInit = t.Function("fn.ViewInit", "inventory", kViewInitAfter, -12);
    Q.getEntityComponent = t.Function("fn.GetEntityComponent", "inventory", kGetEntityComponent);
    Q.getEntity = t.Function("fn.GetEntity", "inventory", kGetEntity);
    Q.itemLookup = t.Function("fn.ItemInfoLookup", "inventory", kItemLookupAfter, -16);
    const char* I = "keen::ItemInfo";
    Q.itemName = t.Field("ItemInfo.name", "inventory", I, "name");
    Q.itemCategory = t.Field("ItemInfo.category", "inventory", I, "category");
    Q.itemWeaponType = t.Field("ItemInfo.weaponCategoryReference", "inventory", I, "weaponCategoryReference");
    Q.itemAmmoType = t.Field("ItemInfo.ammunitionType", "inventory", I, "ammunitionType");
    Q.itemMaxStack = t.Field("ItemInfo.maxStackSize", "inventory", I, "maxStackSize");
    // the equipment kind QD tells apart: the unequip sound's reference (one per kind: helmets, gloves, legs, ...)
    Q.itemEquipType = t.Field("ItemInfo.unequipSfx", "inventory", I, "unequipSfx");
    Q.itemEquipSlot = t.Field("ItemInfo.equipment.slot", "inventory", I, "equipment.slot");
    Q.itemDebugName = t.Field("ItemInfo.debugName", "inventory", I, "debugName");
    t.Fixed("ecs.registry", "inventory", 0x148, "ECS registry: +0x148 entity map (+0x08 used, +0x10 capacity, +0x28 ids), +0x188 "
                                                "records (+0x18 bits); component types are detected at run time; item state 0x14 bytes");

    // ---- words ----
    Q.locaText = t.Function("fn.LocaText", "words", kLocaAfter, -18);
    Q.locaDb = t.Code("uiState.locaDb", "words", kLocaDb1, 2, kLocaDb2, 2, 0x1000, 0x100000);
    t.Fixed("loca.store", "words", 0x198, "the game client's text store (+0xf0): +0x198 used, +0x1a0 capacity, +0x1b8 keys, +0x1d0 "
                                          "entries (+0x18 text, +0x20 length)");

    // ---- the character ----
    {
        uint8_t* use = t.Function("save.use", "character", kSaveUse);
        uint8_t* check = use ? t.CallTarget(use + 30) : nullptr;
        t.Derived("fn.SaveCheck", "character", check ? int64_t(check - s.base) : -1, use ? "no call there" : "signature not found");
        Q.saveManager = t.Code1("client.saveManager", "character", kSaveUse, 19, 4, 0x10, 0x1000000);
        const uint64_t busy = t.At("save.busy", "character", check, 0, "8B 82 ?? ?? ?? ?? 3C 01 74 ?? 80 BA", 2, 4, 1, 0x1000000);
        Q.saveStep = t.At("save.step", "character", check, 10, "80 BA ?? ?? ?? ?? 03", 2, 4, 1, 0x1000000);
        const uint64_t asked = t.Code1("save.asked", "character", kSaveFill, 3, 4, 1, 0x1000000);
        Q.saveLoaded = t.Code1("save.loaded", "character", kSaveFill, 10, 4, 1, 0x1000000);
        Q.saveId = t.Code1("save.id", "character", kSaveFill, 20, 4, 1, 0x1000000);
        t.Check("save.busy", busy && asked == busy + 4 && Q.saveLoaded == busy + 6 && Q.saveStep == busy + 8 && Q.saveId == busy + 12,
                "the save manager's fields are not where the load writes them");
        Q.saveUse = use;
    }

    // ---- keep marks ----
    Q.slot = t.Function("fn.ItemSlot", "keep", kSlot);
    Q.drawImage = t.Function("fn.DrawImage", "keep,silhouette", kDrawImage);
    Q.drawReal = Q.drawImage ? Q.drawImage + 11 + [&] { int32_t r = 0; s.read(Q.drawImage + 7, &r, 4); return r; }() : nullptr;
    t.Derived("fn.DrawImageReal", "keep,silhouette", Q.drawReal && StartsWith(t, Q.drawReal, kDrawReal) ? int64_t(Q.drawReal - s.base) : -1,
              "DrawImage's thunk leads to other code");
    Q.nineSlice = t.Function("fn.NineSlice", "keep", kNineSlice);
    Q.bundle = t.Code("g.uiAssets", "keep", kTile, 14, kFocus, 14, 0x10, 0x1000);
    Q.glowBoxSmall = t.Field("assets.glowBoxSmall", "keep", "keen::FbUiBundle", "primitives.glowBoxSmall");
    t.Fixed("ui.style", "keep", 0x80, "a character style's +0x80 (bold); widget scratch 0x80 bytes");

    // ---- the glow ----
    Q.next = t.Function("fn.ComponentNext", "glow", kNext);
    Q.setter = t.Function("fn.SetHighlight", "glow", kSetter);
    Q.instance = t.Function("fn.RenderInstance", "glow", kInstance);
    Q.palette0 = t.Function("glow.palette0", "glow", kPalette0);
    Q.palette1 = t.Function("glow.palette1", "glow", kPalette1);
    t.Check("glow.palette1", Q.palette0 && Q.palette1 && t.CallTarget(Q.palette0 + 3) == t.CallTarget(Q.palette1 + 3),
            "the palette calls go to different functions");
    t.Fixed("glow.render", "glow", 0x78, "render instance +0x78 group, +0x108 resource (+0x38 asset: +0x6c mesh, +0x70 count), +0x38 "
                                         "transform; system state +0x30 registry, +0x1c8 model slots, +0x4b8/+0x4ba reads/writes; the "
                                         "render systems and the scene's renderer are found at run time");

    // ---- chests through walls ----
    Q.spatial = t.Function("fn.SpatialHud", "silhouette", kSpatial);
    Q.begin = t.Function("fn.BeginWidget", "silhouette", kBegin);
    Q.end = t.Function("fn.EndWidget", "silhouette", kEnd);
    Q.clientView = t.Code("client.view", "silhouette", kView1, 2, kView2, 2, 0x100, 0x100000);
    t.Fixed("ui.client", "silhouette", 0x38, "the UI's client: *(**(G + 0xd0) + 0x38); window *(G + 0x10) + 0x18 viewport");

    // ---- key hints ----
    Q.hintEntrySize = t.Imm("hint.entrySize", "hints", kHintStep, 6, 1, 0x40, 0x80);
    t.Check("hint.entrySize", Q.hintEntrySize % 8 == 0, "not a multiple of 8");
    Q.hintBar = t.Function("fn.HintBar", "hints", kHintBar);
    Q.hintEntry = FunctionHolding(t, "fn.HintEntry", "hints", kHintEntryBody);
    Q.uiBindings = t.Code("ui.bindings", "hints", kBindings1, 2, kBindings2, 2, 0x1000, 0x100000);
    t.Fixed("hint.record", "hints", 0xc4, "an action's binding record (0xc4 bytes, +0x0c modifier); entry +0x1a flags, +0x1b own "
                                          "text, +0x20 text");

    // ---- keys ----
    Q.uiScreen = t.Code("uiClient.screen", "keys", kScreen1, 2, kScreen2, 2, 0x100, 0x10000);
    Q.textEdit = t.Code("uiState.textEdit", "keys", kTextEdit1, 2, kTextEdit2, 2, 0x1000, 0x100000);
    t.Fixed("client.uiClient", "keys", 0x1f0, "game client + 0x1f0 = the UI client (as Embervale)");

    // ---- stations and events ----
    ResolveHost(t);
    Q.stationSite = t.Function("station.acceptAlloc", "stations", kStationSite);
    Q.allocEvent = t.Function("fn.AllocEvent", "events", kAllocEvent);
    Finish(t);
}

} // namespace qd_layout
