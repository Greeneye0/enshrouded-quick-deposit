#pragma once
// Quick Deposit's game layout: every game value it depends on, found in the running build by layout::Table (layout.h;
// tools/patchsim/DESIGN.md). The same Resolve runs in the game (client and dedicated server) and in the offline replay
// (tools/patchsim/replay). A value that is not found is missing, never a stale number: the features that need it switch
// off, the rest of the mod runs.
#include "layout.h"

namespace qd_layout {

struct Layout {
    // ---- deposits: the UI command loop and dispatcher, the game client, the world ----
    uint8_t *loop, *dispatch;
    void** g;                                  // the UI root: *G + 0xd0 = the UI state, *G + 0xc8 = the UI assets
    uint8_t cmdTransfer, cmdSort, cmdSendChat; // UI command numbers, from the dispatcher's own cases
    uint64_t appUi, uiGameClient;              // app -> UI; UI -> the game client
    uint64_t clientWorld, clientPlayer, worldPlayerPos, worldPermissions, worldBases;
    uint64_t chatAllowed, clientChat;          // game client: text chat allowed (0: unknown); the chat store
    // ---- inventories and items ----
    uint8_t *viewInit, *getEntityComponent, *getEntity, *itemLookup;
    uint64_t itemName, itemCategory, itemWeaponType, itemAmmoType, itemMaxStack, itemEquipType, itemEquipSlot, itemDebugName;
    // ---- item names in the game's words ----
    uint8_t* locaText;
    uint64_t locaDb;                           // UI state -> the loca database
    // ---- which character is played ----
    uint8_t *saveUse, *saveFill;
    uint64_t saveManager, saveLoaded, saveStep, saveId;
    // ---- keep marks ----
    uint8_t *slot, *drawImage, *drawReal, *nineSlice;
    uint64_t bundle, glowBoxSmall;             // G -> keen::FbUiBundle; its glowBoxSmall
    // ---- the chest glow ----
    uint8_t *next, *setter, *instance, *palette0, *palette1;
    // ---- chests through walls ----
    uint8_t* spatial;
    uint8_t *begin, *end;
    uint64_t clientView;                       // the client's view matrix (its projection 0x40 after it)
    // ---- key hints ----
    uint8_t *hintBar, *hintEntry;
    uint64_t hintEntrySize, uiBindings;        // uiBindings: UI state + 0x10 + this
    // ---- keys ----
    uint64_t uiScreen, textEdit;               // the UI client's screen byte; UI state: a text field is typed in
    // ---- the host side: Quick Stack Stations, whole-base deposits ----
    uint8_t *perChest, *receive, *hostWorld, *hostLookup, *hostPageList;
    uint8_t *collect, *areaCall, *area, *prop, *current, *entity, *flag, *component;
    uint8_t* stationSite;
    uint8_t* allocEvent;                       // dev: counting events
    // ---- features ----
    bool deposit, sort, inventory, words, chat, character, keep, glow, silhouette, hints, keys, host, wholeBase, stations, events;
};

extern Layout Q;

void ResolveClient(layout::Table& t);
void ResolveServer(layout::Table& t);

} // namespace qd_layout
