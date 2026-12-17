<p align="center"><img src="docs/images/banner.png" alt="Quick Deposit for Enshrouded" width="100%"></p>

Sort backpack items into matching chests at your base. Your timing preferences and character keep lists carry over to Kiln.

## One ZIP for standalone and Kiln

Download **QuickDeposit-1.3.34.zip** from [Releases](https://github.com/Greeneye0/enshrouded-quick-deposit/releases/latest). Kiln is optional. Choose one method.

**Standalone** — Close the game and copy `dbgcore.dll` and the `greeneye` folder beside `enshrouded.exe`. On Linux or Steam Deck, follow `LINUX.txt`.

**Kiln** — Close the game. In your Kiln profile, choose **Add Mod** and select the unopened ZIP. Keep the Greeneye entry enabled to run the mod. Enable **Quick Deposit - Optional Kiln Settings** to use Kiln’s controls, or turn off just that entry for the original controls. Kiln includes the Greeneye runtime by default. If you disabled it, include it again in the runtime installer. Launch through Kiln and enter a world before checking or changing settings. The main menu may show defaults until the first sync.

### Switching from standalone to Kiln

1. Close Enshrouded. Leave the `greeneye` folder in place so the mod can keep using your settings and player data.
2. On Windows, if you're moving all your Greeneye mods to Kiln, move the standalone Greeneye loader (`dbgcore.dll`) out of the game folder. If another mod still needs it, leave it in place and check that mod's instructions before switching.
3. Follow the Kiln steps above.

**Already using Kiln?** Import the updated ZIP into the same profile with **Add Mod**. Keep Greeneye enabled. Your Kiln settings entry can stay off if you prefer the original controls.

# Quick Deposit for Enshrouded

Open your inventory inside your base and press **G twice**. Everything in your backpack goes
into the chest where it belongs, and your chat tells you where it went. One G is still the
game's own Sort Inventory.

Nothing to configure, works on dedicated servers and friends' worlds. Only you
need it installed.

<p align="center"><img src="docs/images/chat-report-sorted.png" alt="Chat report after a deposit" width="420"></p>

## Where things go

Choose **Quick Deposit → Sorting → Sorting preference** in Kiln, or set
`sortingPreference` under `[QuickDeposit]` in `quick-deposit.ini` before launching.
This controls leftover items when sorting is enabled. Quick Deposit still tops up
existing stacks first. It never moves items between chests. If a portrait keeps
going to Building Materials, move **all copies of that portrait** to Art first.

* **Automatic** (default) recognizes dedicated English chest names, even on empty
  chests. Paintings go to Art, Climbing Rose and potted plants to Plants, vanity
  gear to Cosmetics, and building blocks to Building Materials. Plant Fiber and
  harvested Indigo Plant go to Materials. A second Materials chest can take
  overflow when the first is full. Furniture takes Wig Head, rugs, scaffolds,
  farm animal pillows and empty plant pots. Potted plants prefer Plants and
  can use Furniture when Plants is unavailable. Construction Hammer prefers
  Blueprints (also spelled Blue Prints) and can use Tools.
* **Category** looks at what each chest holds first. It groups similar items
  together and falls back to labels when it finds no matching contents.
* **Name** checks chest labels before similar contents. For example, Plant Fiber
  can go to Plants because it shares a word with the label.

With the default rules, an existing copy still takes priority in all three modes.
For a custom `tier2Order`, Automatic keeps your order. Category and Name swap
only the positions of `kind` and `name` if needed. Omitted rules stay omitted.

### Custom categories (optional, INI only)

Close the game and open `greeneye/quick-deposit/quick-deposit.ini` in the game folder.
The same file works with Kiln. Find `[CustomCategories]` and remove the leading
`;` from a sample rule or add your own. Leave all rules commented for normal sorting.

```ini
[CustomCategories]
; Gardening=Climbing Rose,Flower_Pot_Round_Large_Indigo,Reed Seedling
; Furniture=Wig Head,Fur Rug,Scaffold I,Scaffold II,Farm Animal Pillow
; Cooking=Salt,Flour,Sugar
; Brewing=Honey,Water,Chamomile
```

For example, enable the Gardening line and name a chest **Gardening**. Climbing Rose
will go there even if a Plants chest already has a stack. Items already in storage
stay where they are. Use exact names in your game language or internal asset names
for language-independent rules. Matching ignores case. Save as UTF-8.

* Use `Supplies=@Materials` for a whole game category. An individual item wins
  over a category. The first matching rule of equal specificity wins.
* Custom rules run with `tier2=on` before normal stacking in all three sorting
  preferences. Locks, excluded chests, `newItems=stay` and tier 2 filters still apply.
* Among matching chests, partial stacks come first, then the nearest available
  chest. If none can take the item, the usual sorting rules apply.

### Default sorting

The default sequence is

1. **Same item** - every chest in the base gets the chest window's own "Deposit Stacks":
   stacks of items a chest already holds are topped up there.
2. **Everything else**, stack by stack, into a free slot of:
   1. a chest that holds the same item (when several do, the one holding the most of it; its
      partial stacks of it are filled first),
   2. else a chest named for the exact item, a dedicated chest such as Art or Cosmetics,
      or the chest whose items fit it best. For similar contents, food and potions of the same sort first, then
      items whose names share a word with it, then a chest named for it, then the most different
      items of the same kind (category; weapons: same weapon
      type; ammo: same ammo type or the weapons that fire it, e.g. arrows with bows;
      armor: where it is worn, helmets with helmets, boots with boots; shields and wards
      together; rings with rings),
   3. else the chest whose name matches the item, in your game's language: the item's own name,
      then for gear its type as the tooltip shows it ("Head Armor", "Shield"), then
      "Equippable", then single words ("Wands" for a wand, "Bows & Arrows" for arrows). A chest
      named for another type ("Foot Armor") never gets a helmet,
   4. else, for weapons, the chest holding the most weapons,
   5. else the chest nearest to you, gear included (but not a chest named for another type of
      gear).

Your chat then shows where everything went, using your chest names ("Wands: Wand Epic Fire
x1"; unnamed chests are called after what they mostly hold), and `quick-deposit-report.txt`
in `greeneye\quick-deposit\` has the full report. Those chat lines exist only on your screen and
look like the game's own notices; nothing is sent to other players. `chat=short` in the ini trims
them to one line per deposit ("stored 230 items in 4 chests"), `chat=off` turns them off.

Every move is a normal transfer that the host checks and performs, exactly as if you had
dragged the item yourself. The host takes about one transfer per network tick, so they go out
one every `delayMs`; whatever the host didn't take (a dropped command, a full chest) gets another
try in a few retry passes.

The chests that got something glow green (the game's own outline, pulsing, and a silhouette
that shows through walls) while your inventory stays open and for `glowMs` (10 s) after you close
it, so you see where things went.

<p align="center"><img src="docs/images/see-where-it-went.jpg" alt="Chests lit green after a deposit, one seen through the chests in front of it" width="720"></p>

In a world your game hosts, step 1 happens at once for the whole base, the way a Quick Stack
Station deposits around it (chests with "Receive Quick Stacking" off are left out); the
stack-by-stack moves follow for the rest.

## Keeping items in your backpack

Hover a stack in your inventory and press **K**. Kept stacks get a teal border.

Choose **Quick Deposit → Sorting → Lock behavior** in Kiln or edit
`lockBehavior` in `quick-deposit.ini` while the game is closed. Changing this setting
leaves saved marks intact. To change an existing item's behavior, clear its marks
with **K**, then mark it again.

- **All stacks** (`allStacks`, default) keeps all stacks of the item, including
  new stacks you take from a chest.
- **Selected stack only** (`selectedStackOnly`) saves the quantity you mark.
  Mark 50 Plant Fiber and take another 20 from a chest. The next deposit keeps
  50 and can store the extra 20 even if the game combines them into one stack.
  Mark another stack to increase the kept quantity.
- **K on a marked stack** frees that stack. K on the last marked stack ends
  the mark. To keep only part of a stack, split it
  (Ctrl + mouse) and free the part that may go.
- **Gear** (anything that doesn't stack) is marked piece by piece. Its mark ends when it leaves
  you: sold, salvaged or put into a chest. Gear in your grave after a death stays marked.

The kept amount survives sorting: when G merges your stacks, a deposit splits off just the
rest. Kept stacks also hold their slots: right after G sorts your backpack they move back to where
they were, so an order of spells or arrows stays, and everything else stays sorted. Your chat ends with what stayed ("Kept (marked): Straw x50"). The hint bar at the bottom
shows **K Keep in Backpack** and **G Twice: Quick Deposit**.

Each of your characters has its own marks, the same in every world: Quick Deposit knows which
character you play as soon as you enter a world. Marks are saved in `quick-deposit.ini`, a `[Keep.<character id>]` section per character
(`keepItems=Torch,Pikemead's Bulwark #803635338 x1`; a name without an amount keeps every one;
gear is saved with its item id, as tiers can share a name). Freed
stacks are kept again after a restart.

**Quick Stack Stations** run a whole Quick Deposit instead of their own, exactly like G twice:
the whole base, sorting, the chat report, kept items stay. This works everywhere, the host does not
need Quick Deposit:

- In a world your game hosts (solo or with friends joining you), the host part takes the station
  over and deposits at once.
- On a dedicated server or a friend's world, your Quick Deposit keeps the station's own request
  from reaching the host and runs its deposit from your side, chest by chest.

The chests a station fills glow green too.

## What is never moved

<img src="docs/images/backpack-after.png" alt="Backpack emptied, hotbar kept" width="300" align="right">

- Your hotbar (both rows), equipped gear, cosmetics and currency.
- What you marked with K.
- Categories left out of `tier2Categories` (default: none - everything in the backpack grid
  is sorted; your hotbar is what you keep).
- With `newItems=stay`: items no chest holds yet.
- Crafting stations: only storage chests are used.
- Chests whose name starts with `--` (rename one in game, e.g. "--My Stuff"), and chests
  listed in `excludeChests`: they get nothing, not even "Deposit Stacks" top-ups.

<br clear="right">

## Older versions

Updating from 1.1 or older: delete `powrprof.dll`; your `quick-deposit.ini` moves to
`greeneye\quick-deposit\` on the first start. The same DLL still works on its own when renamed
to `powrprof.dll` and put next to `enshrouded.exe`, without the loader.

Works next to EML, Shroudtopia, Auto Loot Plus and Creative Mode. Uninstall: delete
`greeneye\quick-deposit\`, and `dbgcore.dll` with the `greeneye` folder if no other Greeneye
mod is left.

## Settings (`quick-deposit.ini`)

Created on first start in `greeneye\quick-deposit\` (the game folder without the loader);
edit it while the game is closed.

| Key | Default | Meaning |
|---|---|---|
| `enabled` | `1` | `0` turns the mod off |
| `doubleSortMs` | `500` | how quickly the second G must follow; `0` turns double-G off |
| `hotkey` | (none) | optional extra key: a letter, digit, `F1`-`F24`, `Mouse4`..., with `Shift+`, `Ctrl+`, `Alt+`, or a code such as `0x76`; a controller button after a comma: `F6, Pad:LB+A`. It works while you play inside a base, not in menus, on the map or while you type in the chat; the A of `Pad:LB+A` (a chord's face or D-pad button) does not reach the game there |
| `delayMs` | `100` | pause between chest commands (the host takes about one per network tick); each retry pass also waits this much longer than the last. Raise it if chests get skipped on a laggy server |
| `settleMs` | `1500` | the longest wait for the server's changes before the next step and the report (it moves on as soon as your backpack stops changing) |
| `tier2` | `on` | `on`, `dry` (only report the plan) or `off` (only "Deposit Stacks") |
| `excludeChests` | (none) | chest names to skip, comma-separated (besides names starting with `--`) |
| `tier2Categories` | `all` | what step 2 may move: `all` or a list such as `Materials,Weapons` |
| `lockBehavior` | `allStacks` | Choose `selectedStackOnly` to keep the amount marked with K and allow extra stacks to deposit. |
| `sortingPreference` | `automatic` | `automatic` recognizes dedicated chests, `category` favors similar contents, and `name` favors matching labels. |
| `tier2Order` | `item,kind,name,weapons,nearest` | Try each rule in turn. `item` looks for the same item, `kind` looks for similar items, `name` matches labels, `weapons` looks for the most weapons for a weapon, and `nearest` uses the closest eligible chest. Leave out a rule to skip it. Unplaced stacks stay in your backpack. |
| `newItems` | `sort` | `stay` leaves items no chest holds yet in the backpack |
| `chat` | `full` | the deposit report in your chat: `full` (every chest and what stayed), `short` (one summary line) or `off`; the report file always has everything |
| `glowMs` | `10000` | how long the chests a deposit filled glow green after you close the inventory; `0` turns it off |
| `keepKey` | `K, Pad:LS` | over a stack in your inventory: keep it in the backpack; same format as `hotkey`; on a controller it marks the selected slot; it works in the inventory and with a chest open, not while you type; empty turns it off |
| `keepItems` | (none) | what K marked, e.g. `Straw x50,Torch` (no amount: every one); one list per character, under `[Keep.<character id>]` |
| `language` | `auto` | the language of the key hints and chat lines (the report file stays English): `auto` follows the game, or `english`, `german`, `french`, `italian`, `spanish`, `brazilian`, `polish`, `russian`, `ukrainian`, `turkish`, `japanese`, `koreana`, `schinese`, `tchinese`, `thai` |

## Limits

- Only inside a base (flame altar area); the host decides whether you may deposit there.
- The in-game "area deposit" toggle of a chest is not honored.
- Chat lines appear under your own name, and only after the first system message of the
  session has arrived (one comes right after you join).
- Built against game build 1287369 (the 4 November 2026 patch). After a game update the mod
  may stay inactive and log `signature not found`; the game runs normally.
- Bug reports: please attach `greeneye\quick-deposit\quick-deposit.log`,
  `quick-deposit-report.txt` from the same folder, and `greeneye\loader.log`.
- Some antivirus programs distrust DLL mods in general. The Greeneye Loader (`dbgcore.dll`)
  only loads the mods in the `greeneye` folder and forwards everything else to Windows' own
  `dbgcore.dll`; the source is all here.

## Build

`build.bat` with the VS 2022 Build Tools produces `bin\loader\` (`quick-deposit.dll` and
`mod.json` for the Greeneye Loader, `../GreeneyeLoader`) and the same DLL as the standalone
`bin\powrprof.dll`.
`tools\gen_proxy.py` regenerates the powrprof forwarders, and
`tools\sigtest.bat <enshrouded.exe>` checks all signatures against a game build offline.

## How it works

The Greeneye Loader (`dbgcore.dll`, `../GreeneyeLoader`) loads
`greeneye\quick-deposit\quick-deposit.dll` and calls its `GreeneyeModStart`; every hook goes through
the loader. The same DLL also runs on its own as `powrprof.dll`: `enshrouded.exe` imports
`powrprof.dll`, so a copy in the game folder loads first and forwards every export to the system
DLL. Everything runs on the client:

- `client.cpp` hooks the per-frame UI command loop and the UI dispatcher. A second Sort
  Inventory within `doubleSortMs` starts a small state machine: snapshot, per-stack moves and
  "Deposit Stacks" per chest (one every `delayMs`), wait until they arrived, retry passes for what
  is left, report. Commands go through the UI dispatcher as
  the chest window's own transfer command (0x2c).
- `inventory.cpp` reads inventories from the client's ECS registry (learned by hooking
  `ViewInit`), item data from the item database (learned by hooking the item lookup), finds
  every container of the base through the registry's entity table, tells storage chests from
  stations, finds the hotbar, and resolves chest names from the custom string store.
- `host.cpp` is the host's part (in the game that hosts): it wraps the
  per-chest step of a Quick Stack Station's deposit, sets each player's kept amounts aside around
  it, and gets remote players' marks from hidden chat lines (type 255; protocol in `host.h`).
  For G twice in a world it hosts, it adds a marked station event for you and runs that per-chest
  step for every chest of the base, all in one frame. Where another game hosts, it catches the
  interaction event pressing E on a station allocates and drops it, so the client deposits instead.
- `silhouette.cpp` draws the lit chests over the HUD (Find's silhouettes): each chest's mesh
  from the game's content files, rasterized against its own depth only.
- `glow.cpp` lights the chests a deposit filled: highlight group 6 on their render instances
  through the renderer's own setter, coloured green by redirecting that group's two palette calls
  (from Find's native highlight, which uses group 7).
- `chat.cpp` hooks the chat log's append to learn this client's sender fields and posts the
  result lines into the local chat log.

## License

[MIT](LICENSE)

## Building the optional controls

Run `kiln/build.ps1` with the .NET SDK and Kiln installed to build the optional controls. The standalone build needs neither.
