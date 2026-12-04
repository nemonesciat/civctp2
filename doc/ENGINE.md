# CTP2 Engine Guide

A map of the Call to Power II engine for people about to change it: where things live, how
the pieces talk to each other, and where to start for common kinds of change.

Paths are relative to `ctp2_code/` unless they start with `ctp2_data/`. This guide describes
the code as of the `overhaul` branch. When it and the code disagree, the code wins: please
fix the guide.

---

## The big picture

CTP2 is a single-threaded C++ program built around four ideas:

1. **Almost every rule is data.** Units, advances, buildings, governments, terrain, AI goals
   and personalities are records loaded from text files in `ctp2_data/` at startup. The
   C++ code defines *which fields exist*; the text files supply the values.
2. **Game actions are events.** Moving, attacking, founding a city or starting a turn is
   queued as a *game event* and processed in order. Code and scripts can hook every event
   before, during or after it happens.
3. **Scripts extend it.** SLIC, the game's built-in scripting language, handles events and
   calls a library of built-in functions. Scenarios and mods use it heavily.
4. **Objects are handles into pools.** A `Unit`, `Army` or `TradeRoute` is a small ID; the
   real data lives in a pool and is reached through `->`.

```
 ctp2_data/*.txt ──parse──▶ g_theXxxDB (records) ◀──read── game rules, AI, UI
                                                     │
  UI input ─┐                                        ▼
  AI       ─┼─▶ g_gevManager (event queue) ──▶ pre (SLIC) ─▶ primary (C++) ─▶ post (SLIC)
  SLIC     ─┘                                        │
                                                     ▼
                                  game state: g_player[], g_theWorld, unit/army/city pools
```

## Source tree

| Folder | What's in it |
|---|---|
| `ctp/` | Program entry point and app lifecycle (`civ3_main.cpp`, `civapp.cpp`), the Visual Studio solution, debug tools (`ctp2_utils/`). |
| `gs/` | **Game state**, the core of the game. See below. |
| `ai/` | The computer players: strategy, city management, diplomacy, map analysis. |
| `robot/` | AI support code: path finding (`pathing/`) and helpers. |
| `ui/` | Interface toolkit, game screens, layout language, multiplayer lobby. |
| `gfx/` | Rendering: map tiles (`tilesys/`), unit and effect sprites (`spritesys/`). |
| `sound/` | Sound effects and music. |
| `net/` | Multiplayer networking. |
| `mapgen/` | Map generator plug-ins, each built as its own DLL. |
| `os/` | Platform abstraction for Windows, Linux and SDL. |
| `libs/` | Bundled third-party libraries: SDL2, FFmpeg, FreeType, zlib, libtiff, anet. Treat as read-only. |

### Inside `gs/`

| Folder | What's in it |
|---|---|
| `gs/gameobj/` | Game objects and rules: `Player`, `Unit`/`UnitData`, `Army`/`ArmyData`, `CityData`, combat (`CTP2Combat.cpp`), science, trade, diplomacy agreements, pollution, barbarians, end-game, and the C++ event handlers (`*event.cpp`). |
| `gs/world/` | The map: `World` (`g_theWorld`), `Cell`, `MapPoint`, map generation (`wldgen.cpp`). |
| `gs/newdb/` | The database: `.cdb` schema files and the C++ generated from them. |
| `gs/dbgen/` | `ctpdb`, the tool that turns `.cdb` schemas into C++. |
| `gs/database/` | Older, hand-written databases: strings (`StrDB`), high scores, movies, profile. |
| `gs/events/` | The game event system. |
| `gs/slic/` | The SLIC scripting language: compiler, runtime and built-in functions. |
| `gs/fileio/` | Saving and loading, data file lookup (`CivPaths`), scenarios. |
| `gs/utility/` | Game setup (`gameinit.cpp`), turn counting (`newturncount.cpp`), helpers. |

## Startup and the main loop

**Startup** runs in `CivApp::InitializeApp` (`ctp/civapp.cpp`):

1. `gameinit_InitializeGameFiles()` reads `ctp2_data/default/gamedata/gamefile.txt`, which
   names the data file for each database (`Units.txt`, `Advance.txt` and so on).
2. `CivApp::InitializeAppDB()` creates each database (`g_theUnitDB = new
   CTPDatabase<UnitRecord>`), parses its file, then calls `ResolveReferences()` on all of
   them, so a unit's `EnableAdvance ADVANCE_CLASSICAL_EDUCATION` becomes a link to that
   advance record.
3. The UI starts, then `CivApp::InitializeGame` builds or loads a game.

**The main loop** is `CivApp::Process`. Each pass gives a time slice to, in order: networking
(`ProcessNet`), the interface (`ProcessUI`), SLIC (`ProcessSLIC`), the AI (`ProcessRobot`),
sound, and finally the event queue (`g_gevManager->Process()`).

## The database: from schema to game rules

This is the most important pipeline for an overhaul, because most balance and new-feature
work touches it.

```
gs/newdb/unit.cdb ──ctpdb──▶ gs/newdb/UnitRecord.h/.cpp ──compiled into──▶ ctp2.exe
   (schema)          (build)       (generated, git-ignored)                    │
                                                                                ▼
                        ctp2_data/default/gamedata/Units.txt ──parsed at startup──▶ g_theUnitDB
```

- **Schemas** live in the 34 `gs/newdb/*.cdb` files, one per record type: `unit.cdb`,
  `advance.cdb`, `building.cdb`, `government.cdb`, `terrain.cdb`, `goal.cdb`,
  `strategy.cdb`, `personality.cdb` and so on. A schema lists each field's name and type:
  `Int`, `Float`, `Bit` (a flag), `Bits` (a set of flags), `Record` (a link to another
  record, optionally an array), structs, and more.
- **The build runs `ctpdb`** (built from `gs/dbgen/`) on each `.cdb`. It generates
  `XxxRecord.h/.cpp` with a typed getter per field and a parser for the text format. The
  generated files are git-ignored: never edit them, edit the `.cdb`.
- **At runtime**, look a record up by index and read its fields:

  ```cpp
  const UnitRecord *rec = g_theUnitDB->Get(unitType);
  double moves = rec->GetMaxMovePoints();
  ```

**To add a new rule field:** add it to the `.cdb`, rebuild, use the new `GetXxx()` getter in
the code, then set the value in the data file. Prefer optional fields with sensible
defaults, so existing mods that don't set the field keep working.

### Where data files are found

`CivPaths::FindFile` (`gs/fileio/CivPaths.cpp`) searches, first match wins:

1. The current **scenario** folder (language subfolder, then `default`).
2. The current **scenario pack** folder (same order).
3. Extra **mod** data paths, if any are configured.
4. `ctp2_data/english/…`, then `ctp2_data/default/…`.

Each step looks in the matching asset folder: `gamedata`, `aidata`, `uidata`, `graphics/sprites`
and so on. `civpaths.txt`, next to the executable, lists these folder names. This lookup is
why scenarios and mods can override any single file without copying the rest.

## Game events

Defined in `gs/events/`. Every event type is one line in `GameEventDescription.h`:

```cpp
EVENT(BeginTurn,  "Begin a player's turn", "%P%i")
EVENT(CreateCity, "Create a city ...",     "%P%l%i%i&c")
```

There are about 240 of them. The macro generates the `GEV_BeginTurn` enum value and its
description. The third column is the event's argument signature; read it alongside the
existing `AddEvent` calls for that event. `BeginTurn`, for example, takes a player and an
integer (the round), as in the call below.

**Raising an event** queues it:

```cpp
g_gevManager->AddEvent(GEV_INSERT_Tail, GEV_BeginTurn,
                       GEA_Player, player, GEA_Int, round, GEA_End);
```

**Handling an event** happens in three stages (`GAME_EVENT_PRIORITY` in `GameEventTypes.h`):

| Stage | Who | Purpose |
|---|---|---|
| `GEV_PRI_Pre` | SLIC handlers marked `pre` | Runs before the event; can cancel it. |
| `GEV_PRI_Primary` | C++ callbacks | Does the actual work. |
| `GEV_PRI_Post` | SLIC handlers marked `post` | Reacts after the event has happened. |

C++ callbacks are registered at startup in the `*event.cpp` files, for example
`unitevent_Initialize()` in `gs/gameobj/unitevent.cpp`:

```cpp
g_gevManager->AddCallback(GEV_KillUnit, GEV_PRI_Primary, &s_KillUnitEvent);
```

**To find what happens when X happens:** find `EVENT(X` in `GameEventDescription.h`, then
search the code for `GEV_X` to see who raises it and who handles it.

## SLIC scripting

`gs/slic/` contains the compiler (grammar in `slic.y` and `slic.l`), the runtime
(`SlicEngine`) and about 330 built-in functions. Scripts are the `.slc` files in
`ctp2_data/.../gamedata/` and in scenario folders, and are compiled when the game loads. A
handler looks like this:

```c
HandleEvent(KillUnit) 'MyHandler' pre {
    // runs before every KillUnit event
}
```

Built-in functions are declared with the `SLICFUNC` macro in `gs/slic/SlicFunc.h`,
implemented in `slicfunc.cpp` (AI-related ones in `slicfuncai.cpp`) and registered in
`SlicEngine.cpp`. **To give modders a new capability**, add a SLIC function, so the feature
can be used and tuned from scripts without touching C++.

## Game objects

- **Handles and pools.** `Unit` (`gs/gameobj/Unit.h`) derives from `ID`; its `->` operator
  returns the `UnitData` stored in `g_theUnitPool`. `Army`/`ArmyData`, `TradeRoute`,
  `Agreement` and others follow the same pattern. Copy handles freely; check `IsValid()`
  before use, because the object may have been destroyed.
- **Cities are units.** A city is a `Unit` whose data carries a `CityData`
  (`unit->GetCityData()`). Production, growth, happiness and buildings live in `CityData`.
- **Players** are `g_player[index]` (`gs/gameobj/Player.cpp`). The `Player` holds cities,
  armies, gold, science, government and diplomacy.
- **The map** is `g_theWorld`: `GetCell(MapPoint)` returns a `Cell` holding terrain, tile
  improvements, units and the city, if any.

### The turn cycle

`newturncount.cpp` raises `GEV_BeginTurn` for each player in turn. `Player::BeginTurn` then
runs the per-turn work in steps whose names say what they do: `BeginTurnScience`,
`BeginTurnProduction`, `BeginTurnUnits`, `BeginTurnImprovements`, `BeginTurnPollution`,
`BeginTurnAgreements` and so on. For computer players, `CtpAi::BeginTurn` runs as well (see
below). `Player::EndTurn` closes the turn.

## The AI

The AI lives in `ai/`; `ai/ctpai.cpp` (`CtpAi`) is the entry point, and its `BeginTurn` is
the best place to start reading. Each turn, for each computer player:

| Component | File | Job |
|---|---|---|
| `Governor` | `ai/CityManagement/governor.cpp` | Runs the empire: picks government, tax and science sliders, city build queues, tile improvements, trade routes, military readiness. |
| `Diplomat` | `ai/diplomacy/Diplomat.cpp` | Diplomacy: regard for other players, proposals, threats, responses. Picks the current *strategy*. |
| `MapAnalysis` | `ai/mapanalysis/` | Keeps grids over the whole map of enemy threat, allied power and city value, which the other components query by position. |
| `Scheduler` | `ai/strategy/scheduler/` | Military and expansion planning: creates **goals** (attack this city, explore there, settle here), scores them, and matches **agents** (armies) to goals through **plans**. |

**Most AI behaviour is tuned in data**, not code: `ctp2_data/default/aidata/` holds goal
definitions (`Goals.txt`), strategies, personalities, build lists and diplomacy settings.
Their schemas are `goal.cdb`, `strategy.cdb`, `personality.cdb` and `diplomacy.cdb`. Try
data changes before code changes.

Path finding is in `robot/pathing/` (`Astar`, `UnitAstar`). For AI debugging, build the
`Logging-SDL` configuration; it writes detailed logs of AI decisions.

## User interface

| Folder | What's in it |
|---|---|
| `ui/aui_common/` | The widget toolkit: windows, buttons, lists, text. |
| `ui/aui_sdl/`, `ui/aui_directx/` | Backends that draw the toolkit with SDL2 (current) or DirectX (legacy). |
| `ui/aui_ctp2/` | Game-specific widgets and input handling, such as keyboard shortcuts in `keypress.cpp` and selection in `SelItem.cpp`. |
| `ui/interface/` | The game's screens and dialogs: city view, science, diplomacy, trade and more (about 130 files). |
| `ui/ldl/` | The parser for **LDL**, the layout language. |
| `ui/netshell/` | The multiplayer lobby. |

Screen layouts (positions, sizes, images, fonts) are **LDL text files** in
`ctp2_data/default/uidata/layouts/` (about 90 files), loaded at runtime. Many interface changes
need only an `.ldl` edit, not C++.

## Graphics and sound

- `gfx/tilesys/` draws the map: terrain tiles, rivers, borders, tile improvements.
- `gfx/spritesys/` draws units, cities and effects from the `.spr` sprite files in
  `ctp2_data/default/graphics/sprites/`.
- `sound/` plays effects and music; `soundmanager.cpp` is the entry point.

## Saving and loading

`GameFile::Save` (`gs/fileio/GameFile.cpp`) writes every system in turn into a `CivArchive`;
each class has a `Serialize(CivArchive &)` method. **Adding a field to a saved class breaks
old saves** unless loading checks the save version. Keep that in mind for any change to
`Player`, `UnitData`, `CityData` or the AI's saved state.

## Map generation

Map generators are plug-in DLLs implementing `IMapGenerator` (`mapgen/IMapGen.h`):
`Plasma2`, `Crater`, `fault` and `geometric`. `gs/world/wldgen.cpp` loads them with
`LoadMapPlugin`. A new map generator can be developed and tested without touching the rest
of the engine, which makes it a good first project, including in another language behind
the same C interface.

## Where to start for common changes

| I want to… | Start here |
|---|---|
| Rebalance units, techs or buildings | `ctp2_data/default/gamedata/*.txt`. No code needed. |
| Add a new rule field | `gs/newdb/*.cdb`, then the code that should use it. |
| Change what happens when something happens | `EVENT(...)` in `GameEventDescription.h`, then search for `GEV_...`. |
| Change combat | `gs/gameobj/CTP2Combat.cpp`. |
| Change city growth, production or happiness | `gs/gameobj/CityData.cpp`, `Happy.cpp`. |
| Change how the AI plays | `ctp2_data/default/aidata/` first, then `ai/ctpai.cpp`, the `Governor` and the `Scheduler`. |
| Change a screen's layout | `ctp2_data/default/uidata/layouts/*.ldl`. |
| Change a screen's behaviour | `ui/interface/`. |
| Give scripts a new ability | `gs/slic/SlicFunc.h` and `slicfunc.cpp`. |
| Change the map generator | `mapgen/`. |

## Further reading

- `ai/strategy/scheduler/README.txt` and `Scheduler.txt`: notes on the AI planning system.
- `doc/dev/ctp2_dev.tex`: the Apolyton developer notes.
- The [Apolyton CTP2 Source Code Project forum](https://apolyton.net/forum/other-games/call-to-power-2/ctp2-source-code-project),
  where two decades of modding and code knowledge live.
