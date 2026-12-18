#include "kiln_controls.h"
#include <windows.h>
#include <atomic>
#include "voiceline.h"
#include "character.h"
#include "chat.h"
#include "client.h"
#include "config.h"
#include "inventory.h"
#include "glow.h"
#include "hints.h"
#include "lang.h"
#include "host.h"
#include "silhouette.h"
#include "station.h"
#include "keep.h"
#include "log.h"
#include "place.h"
#include "layout_table.h"
#include "scan.h"
#include "../../common/greeneye.h"
#ifdef QD_BRIDGE
#include "../dev/bridge.h"
namespace bridge_ops { void Register(); }
#endif

#define QD_VERSION "1.3.35"

bool LoadProxyTargets();

static Config g_config;
static std::atomic<unsigned> g_hotkeyRun{0}; // a hotkey thread runs while this is its number
static HANDLE g_hotkeyThread = nullptr;
static bool g_keepHints = false;

static DWORD WINAPI HotkeyThread(LPVOID run)
{
    bool wasDown = false;
    while (g_hotkeyRun.load() == static_cast<unsigned>(reinterpret_cast<uintptr_t>(run))) {
        static auto depositFile=g_config.hotkey, keepFile=g_config.keepBinding;
        auto& controls=kiln_controls::link;
        if(RefreshKeys(g_config)){
            depositFile=g_config.hotkey;
            keepFile=g_config.keepBinding;
            controls.next=0;
        }
        if(controls.Poll("quick-deposit")){
            controls.Field(1,controls.enabled);
            auto number=[&](int slot,int& value,int lo,int hi,const char* key){
                if(controls.Field(slot,value,lo,hi))
                    WritePrivateProfileStringA("QuickDeposit",key,std::to_string(value).c_str(),greeneye::DataPath("quick-deposit.ini"));
            };
            number(2,g_config.doubleSortMs,0,2000,"doubleSortMs");
            number(3,g_config.glowMs,0,60000,"glowMs");
            number(4,g_config.delayMs,0,2000,"delayMs");
            number(5,g_config.settleMs,200,10000,"settleMs");
            auto set=[](const char* name,const char* value){
                WritePrivateProfileStringA("QuickDeposit",name,value,greeneye::DataPath("quick-deposit.ini"));
            };
            int mode=int(g_config.tier2);
            if(controls.Field(6,mode,0,2)){
                g_config.tier2=Tier2Mode(mode);
                set("tier2",mode==2?"on":mode==1?"dry":"off");
            }
            if(controls.Field(7,g_config.newItemsStay))set("newItems",g_config.newItemsStay?"stay":"sort");
            int chatMode=int(g_config.chat);
            if(controls.Field(8,chatMode,0,2)){
                g_config.chat=chat::Mode(chatMode);
                set("chat",chatMode==2?"off":chatMode==1?"short":"full");
            }
            // Keep retired slot 9 unused even when paired with an older companion.
            int preference = int(g_config.sortingPreference);
            if (controls.Field(10, preference, 0, 2)) {
                g_config.sortingPreference = SortingPreference(preference);
                set("sortingPreference", preference == 2 ? "name" : preference == 1 ? "category" : "automatic");
            }
            int lock = int(g_config.lockBehavior);
            if (controls.Field(11, lock, 0, 1)) {
                g_config.lockBehavior = LockBehavior(lock);
                set("lockBehavior", lock ? "selectedStackOnly" : "allStacks");
            }
            controls.Key(0,depositFile,g_config.hotkey);
            controls.Key(1,keepFile,g_config.keepBinding);
            client::QueueControls(g_config,controls.enabled);
            controls.Done();
            keep::SetBinding(g_config.keepBinding);
            place::SetBindings(g_config.hotkey, g_config.keepBinding);
            if (g_keepHints)
                hints::SetKeep(g_config.keepBinding);
        }
        // Only while playing inside a base with nothing being typed (place.h): a letter typed in the
        // chat, or the key on the map or the pause menu, deposited before. A press counts only when
        // it begins there.
        bool down = greeneye::input::Held(g_config.hotkey);
        if (controls.enabled && down && !wasDown && place::DepositKeys())
            client::RequestDeposit(g_config);
        wasDown = down;
        Sleep(20);
    }
    return 0;
}

static void StartHotkey()
{
    unsigned run = ++g_hotkeyRun;
    g_hotkeyThread = CreateThread(nullptr, 0, HotkeyThread, reinterpret_cast<LPVOID>(static_cast<uintptr_t>(run)), 0, nullptr);
}

static void StopHotkey()
{
    ++g_hotkeyRun;
    if (g_hotkeyThread) {
        if (WaitForSingleObject(g_hotkeyThread, 500) != WAIT_OBJECT_0)
            Log("hotkey thread did not stop in time");
        CloseHandle(g_hotkeyThread);
        g_hotkeyThread = nullptr;
    }
}

// Every game value Quick Deposit uses, found in this build (layout_table.cpp): through the Greeneye Loader's find and
// read (the game's code as it was before any hook), or straight from memory standalone. A feature whose values are
// missing is off; the rest runs.
static layout::Source LayoutSource()
{
    auto log = [](const char* line) { Log("%s", line); };
    if (const GreeneyeHost* host = greeneye::Host())
        return layout::GameSource(host, log);
    layout::Source s;
    s.base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(s.base);
    s.size = reinterpret_cast<IMAGE_NT_HEADERS64*>(s.base + dos->e_lfanew)->OptionalHeader.SizeOfImage;
    s.find = [](const char* pattern) { return FindUnique(pattern); };
    s.read = [](const void* p, void* out, size_t n) { memcpy(out, p, n); };
    s.log = log;
    return s;
}

static void ResolveLayout(bool server)
{
    layout::Table table(LayoutSource(), "Quick Deposit");
    if (server)
        qd_layout::ResolveServer(table);
    else
        qd_layout::ResolveClient(table);
    table.Report();
}

// Settings, hooks, bridge and hotkey.
static void StartMod()
{
    g_config = LoadConfig();
    if (!g_config.enabled) {
        Log("disabled in quick-deposit.ini");
        return;
    }
    ResolveLayout(false);
    if (!client::Init()) {
        Log("inactive: this game version is not supported");
        return;
    }
    client::SetConfig(g_config);
    keep::Load(g_config.keepItems, g_config.keepKey);
    keep::SetBinding(g_config.keepBinding);
    place::SetBindings(g_config.hotkey, g_config.keepBinding);
    voiceline::SetEnabled(!g_config.noFun);
    character::Init();
    bool keepShown = keep::Init();
    if (!keepShown)
        Log("keep marks: kept items from quick-deposit.ini still stay, but are not shown");
#ifdef QD_BRIDGE
    station::Init();
#endif
    host::Init();
    glow::Init();
    silhouette::Init();
    lang::SetOverride(g_config.language);
    chat::SetMode(g_config.chat);
    g_keepHints = keepShown;
    hints::Init(g_config.doubleSortMs > 0);
    hints::SetKeep(keepShown ? g_config.keepBinding : greeneye::input::Binding{});
    place::Init();
#ifdef QD_BRIDGE
    bridge_ops::Register();
    bridge::Start(QD_VERSION "-dev");
#endif
    Log("ready: G twice in the inventory%s%s", g_config.doubleSortMs ? "" : " (off)", g_config.hotkey.Unbound() ? "" : ", plus a hotkey");
    StartHotkey();
}

// Starts Quick Deposit once per process: the standalone powrprof.dll and the Greeneye Loader's
// copy may both be installed, and the first to start wins (a reload belongs to the first).
static bool StartQuickDeposit(const char* how, const GreeneyeHost* host)
{
    if (!greeneye::ClaimProcess(L"QuickDeposit", host))
        return false;
    LogInit(host && greeneye::HostHasHooks(host) && host->generation > 1);
    Log("Quick Deposit " QD_VERSION " loaded (%s)", how);
    StartMod();
    return true;
}

// Greeneye Loader (greeneye\quick-deposit\quick-deposit.dll): quick-deposit.ini, its log and
// report live in that folder; an existing quick-deposit.ini moves there from the game folder once.
// With the loader's API 2 every hook goes through the loader, so Quick Deposit can be reloaded
// while the game runs; what it learned from the game (chat sender, ECS registries, item
// databases) is kept by the loader across reloads.
// The dedicated server: only the host's part (host.h), so Quick Stack Stations leave the items
// players keep. Its log is quick-deposit.log in the server's greeneye\quick-deposit\.
static bool StartServer(const GreeneyeHost* host)
{
    if (!greeneye::ClaimProcess(L"QuickDeposit", host))
        return false;
    LogInit(greeneye::HostHasHooks(host) && host->generation > 1);
    Log("Quick Deposit " QD_VERSION " server companion loaded");
    ResolveLayout(true);
    bool ok = chat::Init() && host::Init();
    Log(ok ? "server: Quick Stack Stations leave the items players keep" : "server: inactive (see above)");
    return ok;
}

GREENEYE_MOD_START
{
    if (!greeneye::HostOk(host))
        return false;
    if (host->side == kGreeneyeServer) {
        greeneye::UseHost(host);
        greeneye::SetDataDir(host->modDir);
        return StartServer(host);
    }
    if (host->side != kGreeneyeClient)
        return false;
    greeneye::UseHost(host);
    if (greeneye::Host()) {
        chat::UsePersistentState(static_cast<uint64_t*>(host->keep("quick-deposit.chat", 5 * sizeof(uint64_t))));
        inv::UseKept(host);
    }
    // Kiln can run this DLL from a versioned Library directory. Keep the
    // player's INI (including per-character keep lists) beside the game.
    greeneye::SetDataDir(kiln_controls::Storage(host->modDir, "quick-deposit"));
    greeneye::Migrate("quick-deposit.ini");
    kiln_controls::Import(L"quick-deposit.ini");
    return StartQuickDeposit(host->generation > 1 ? "Greeneye Loader, reloaded" : "Greeneye Loader", host);
}

// Before a newer Quick Deposit replaces this one: not while a deposit runs; then the hotkey thread
// and the dev bridge stop. If the newer one fails to start, they start again.
static bool HotPrepare()
{
    if (client::DepositBusy())
        return false;
    StopHotkey();
#ifdef QD_BRIDGE
    bridge::Stop();
#endif
    Log("stopping for a reload");
    return true;
}

static bool HotReady()
{
    return true;
}

static void HotResume()
{
    StartHotkey();
#ifdef QD_BRIDGE
    bridge::Start(QD_VERSION "-dev");
#endif
    Log("the reload failed; carrying on");
}

static const GreeneyeHot kHot = {sizeof(GreeneyeHot), &HotPrepare, &HotReady, &HotResume};
GREENEYE_MOD_HOT
{
    return &kHot;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(instance);
    // Under any other name this is the Greeneye Loader's copy, started by GreeneyeModStart.
    if (!greeneye::LoadedAs(instance, L"powrprof.dll"))
        return TRUE;
    if (!LoadProxyTargets())
        return FALSE;

    // Only act inside the game itself, not tools that happen to load powrprof.dll from here.
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (!wcsstr(_wcslwr(exe), L"\\enshrouded.exe"))
        return TRUE;

    // Hook now, before the game's code runs, so the patch never races a running frame.
    greeneye::UseGameDirForData();
    StartQuickDeposit("standalone", nullptr);
    return TRUE;
}
