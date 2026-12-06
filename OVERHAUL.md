# Call to Power II Overhaul

*Working title; a name for this edition is still to be decided.*

A free, non-commercial overhaul of **Call to Power II** (Activision, 2000), built on the
[Apolyton CTP2 Source Code Project](https://github.com/civctp2/civctp2), which has
maintained the game's released source code since Activision published it in 2003.

The game never got a sequel. This project improves and extends it, while staying a game
you can still mod the way you mod CTP2 today.

> **Status:** early. The code builds on Windows with Visual Studio 2022 and reaches the
> main menu. No gameplay changes yet.

---

## Roadmap

The work happens in three phases, in order. Issue numbers such as #458 refer to the
[upstream issue tracker](https://github.com/civctp2/civctp2/issues).

### Phase 1: Foundation

Make the project safe to change.

- [x] Automatic Windows builds on GitHub for every push and pull request (#6, #121).
- [x] Crash when a city revolts in an older save (#480).
- [x] Crash on list box clicks that hit no item (#402).
- [x] Freezing on Windows 11 (#432): reported with the DirectX build; the SDL build
      doesn't freeze in the main menu on Windows 11.
- [x] Save-game robustness: reviewed. #253 is debug-build AI assertions with no player
      impact; #429 (saving the minimap recentre) needs a new save format, so it moves to
      Phase 3.

### Phase 2: Playable on a modern PC

Interface, audio and graphics.

- [x] **Audio:** play the ripped music tracks (GOG/Steam) on Windows (#458, #34). The
      SDL build already played them; fixed the track numbering and made chosen tracks
      play immediately.
- [x] **Interface:** high resolutions, UI scaling and widescreen; see the
      [plan](doc/HIGHRES.md).
  - [x] Sharp and integer scaling options (`SharpScaling`, `IntegerScaling`), also on the
        Graphics options screen.
  - [x] Widescreen: the layout already adapts; the 800x600 menu screens get a backdrop
        from the game's globe artwork instead of black.
  - [x] UI scale factor (`UIScale`) with HD art and natively rendered text.
  - [x] Interface size switch in Graphics options; HD mouse cursors; map labels that keep
        their size and stay crisp at every zoom level.
  - [x] Cursor size of its own (`CursorScale`): normal (the original art, also with the
        2x interface), smaller or larger, switched on the Graphics options screen at once.
  - [x] Skip the intro movie at startup (`PlayIntroMovie=No`), also a switch on the
        Graphics options screen.
  - [ ] Left over: wonder movie placement with `UIScale` (unchecked), label centring on
        lopsided button art, a top-bar menu once seen staying on screen.
- [x] **Interface:** known UI bugs: the wages slider (#27, already fixed upstream), the
      diplomacy outcome window (#245), piracy message (#221), pact targets (#231).
      Scenario tests confirm #221 and #231; #245 needs a manual check (it needs UI clicks).
- [x] **Graphics:** sprite glitches: the Nuke's move animation (#394), corrupt rows in a stock
      sprite skipped (#454).
- [x] **Map:** closer zoom levels, and the map drawn at full resolution with `UIScale`
      (sharper when zoomed out); smooth panning; Ctrl+wheel zoom, middle-button drag and
      their options in Gameplay options.

### Phase 3: A better game

Improve the experience, or build a new one on this foundation. Candidates:

- **AI:** war, economy, diplomacy, research and path finding, aiming for strength
  without cheating (#239, #233, #180, #223, #254, #130, #237, #415).
  - [x] AI benchmark: AI-only games with statistics per turn, to measure every AI change
        (`tools/aibench`).
  - [x] Spectator mode: hand your civilisation to the AI and watch, take it back at the
        next round (Ctrl+O or the options screen; see [doc/SPECTATOR.md](doc/SPECTATOR.md)).
  - [x] AI scenario tests (`tools/scentest/tests/ai_*.slc`) and fixes measured with
        the benchmark (150 turns, against the AI before them): faster early expansion
        (settlers before walls, granary and shrine, no public works for 75 turns:
        cities +25%, advances +18%), trade routes with few goods, attacks from cities
        on weak neighbours, science at the maximum with a full treasury, alert instead
        of war readiness at peace, and city sites valued by their tiles' food,
        production, gold and goods instead of fixed terrain scores (a desert coast is
        no longer worth settling; level or slightly better in the benchmark).
  - [x] No more map cheat for settling: the AI looks for city sites only in land it
        has explored and at its edge, guessing the unseen tiles. This costs 9% of its
        cities by turn 150 against the cheating version; it still has 15% more than
        the AI before these fixes. Settlers do not in fact wait for the military:
        they are slow because one costs 740 shields. Keeping each settler's site
        (`feature/ai-early-settlers`) stopped them walking back and forth but made
        no measurable difference, so it is not merged.
  - [x] Idle gold: the AI rush buys again. Its reserve no longer counts research as an
        expense, and big cities are no longer skipped while it has a small one.
        Gold left at turn 150 fell 64% (1548 to 564), score rose 2.9%.
  - [x] New game setup: the Players screen has a row per empire, where each AI's
        empire, personality and difficulty can be chosen (a Civ IV style custom
        game). Each player keeps its own difficulty level, and every rule that
        helps or burdens one player uses it; barbarians and the calendar keep
        the game's level. Map size and world shape are lists on the new game
        screen instead of two popups. Also fixed: a white bar on the new game
        screen at UIScale 2, and "most empires at once" turning 0 into 1.
  - [x] AI diplomacy by power: AIs had no diplomacy with each other at all (no pact or
        alliance in 42 benchmark games of 150 turns, peace almost never). Causes: a
        cold war base regard of 300 between players who had never fought, an inverted
        test that stopped peace offers after turn 19, and pacts and alliances needing
        an embassy the AI never builds. Now: players who never fought start halfway to
        neutral, regard grows with years of peace, trade and a common enemy, a peace
        treaty stands in for the embassy, an outmatched AI accepts peace and
        ceasefires, and AIs fear a runaway leader (the strongest player they know
        with 1.25 times the next one's power) and side with the others against it.
        Benchmark at turn 150: wars -19%, peace 0.24 per empire, the first alliances,
        score +3.2%, advances +3.1%, knowledge +5.3%; military -8% and units lost
        +17%. The benchmark CSV gained diplomacy columns (tools/aibench/diplomacy.py).
  - [x] Empire traits and cultures (doc/EMPIRE_TRAITS.md): every empire has its own
        traits fitting its history (production, food, trade, science, wonders,
        content citizens, land/naval/air attack, hardy units, seafaring, cheap
        armies), the famous empires a little stronger (Egypt: +35% shields toward
        wonders). The seven cultures give their cities a small bonus; a city of
        another culture than its owner's has one unhappy citizen more and 5% fewer
        shields; empires of the same culture like each other more (+50 regard). The
        document is the source: tools/traits/apply_traits.py writes the data.
        Balance by random-empire benchmarks (tools/aibench/civbalance.py): food was
        worth far more than its cost and was halved, wonder bonuses cut by a third;
        per-empire differences are within the noise of 48 games.
  - [x] Empire trait tiers and setting: the great empires of history (Romans,
        Egyptians, Chinese, Greeks, Persians, Mongols, English, Americans,
        Arabians, Spaniards, French, Germans, Russians, Japanese) get about 65
        points of traits, major empires about 25, minor nations about 12; in
        random-empire games the tiers now finish in that order (1.05, 0.84, 0.73).
        Rules screen: Empire traits Historical / Shuffled (within tiers) / Wild /
        Off, saved with the game; the Players screen shows the chosen empire's
        traits.
  - [x] AI wonders: the AI built no wonder before turn 100 (its best city stayed on
        the expansion build list until size 7), and the strategies'
        MaxWonderBuildTurns was never applied. Now an AI city with four cities in
        the empire builds a wonder when it can finish one within that limit (spare
        production), the share of wonder cities grows with difficulty and with a
        wonder trait (Egypt), and wonders a city cannot finish in time are left
        out. Prince, turn 100: 0.32 wonders per empire (was 0.03); turn 150: score
        +4.3%, cities +4.3%, military +12.5%. Deity: wonders much earlier (0.55 by
        turn 50, was 0.05). Difficulty bonuses: the Deity start gold (8000) is spent
        within 25 turns on rush buys (twice the cities by turn 25).
  - [ ] Next, asked for: difficulty bonuses spent well beyond the start (Deity AIs
        end with a third more gold, saving for wonders). Translations of the new setup texts (English for now). More
        balance games for the empire traits.
  - Earlier: fixes for #233 (heal before attacking) and #180 (air fuel) made no
    measurable difference to AI strength, and #239 (razing) is unfinished; all three are
    parked on `feature/ai-gaps`. Next time, start from where the AI is weak (slow
    expansion and research in the benchmark), not from the issue list.
- **Gameplay and balance:** trade and piracy features (#192, #215, #257), a balance pass
  on the tech tree, units and late game.
  - [x] Scenario tests (`tools/scentest`): a script sets up a situation in a small saved
        game, plays one to three turns and checks the result. Every rule fix comes with
        a test that fails before it and passes after.
  - [x] Rule bugs: war discontent shown as 0 (#389), Central Matter Decompiler (#236),
        no message for broken agreements (#162), first water city forgotten on load
        (#212), Great Library texts of building-everywhere wonders (#211), piracy booty
        with several pirates (#117), trade route bookkeeping (#453), `CanCaptureTile`
        taking a whole territory (#73), and units unloaded into an empty enemy city not
        capturing it (a regression). Tests show #208, #52, #54 and #334 already work.
  - [ ] Check: a game ended when a civilisation lost its last city in test games.
- **New and restored content:** the space layer from the first Call to Power (#356),
  plunder of conquered cities (#206), food trade (#196), new diplomacy options.
- **Interface quality-of-life (done):** the advances still needed for the research goal
  (#145), trade routes listed in the tile info (#153), franchise production in the Empire
  Manager (#189), worked tiles shaded in the city window (#247), "(+N)" when several armies
  share a tile, Shift+drag to select several armies with group moves and orders, and menu
  bar buttons that close their menu on a second click.
- **Modding:** new SLIC functions, a mod loader, a new map generator plug-in.
- **Multiplayer:** testing and fixes (#163, #170).
- **Save format:** saves currently stay compatible with the original game (format 66).
  When gameplay changes need new save data, move to a new format and bundle in
  deferred items such as saving the minimap recentre (#429).

## Principles

1. **Free, forever.** Activision's source licence allows personal, non-commercial use
   only. Nothing from this project is ever sold.
2. **Never ship Activision's game files.** The repository holds code and the Apolyton
   data changes only. Players supply the original art, sound and data from their own
   copy of the game (CD, GOG or Steam).
3. **C++, modernized step by step.** No rewrite from scratch. Self-contained new modules
   (for example a map generator plug-in or modding tools) may use another language, such
   as Rust, behind a C interface.
4. **Keep mods, scenarios and saves working.** Where possible, new behaviour is switched
   on through the game's text data files rather than hard-coded, so modders can opt in,
   opt out or tune it.
5. **Small, explained changes.** One improvement per branch, with commit messages that
   say *why*, so anyone can follow what changed relative to the original.

## Repository layout

| Path | What it is |
|---|---|
| `ctp2_code/` | The engine source (C++). See the [engine guide](doc/ENGINE.md). |
| `ctp2_data/` | Game data: rules (`gamedata/`), AI tuning (`aidata/`), UI layouts (`uidata/`). Only Apolyton's changed files are in git. |
| `Scenarios/` | Scenario packs. |
| `bin/` | Build tools used by the Windows build: `flex`, `byacc` and helpers. |
| `NASM/` | The NASM assembler and its Visual Studio integration files, needed to build FFmpeg. |
| `doc/` | Documentation, including the [engine guide](doc/ENGINE.md). |
| `OVERHAUL.md` | This file. |

### Branches

| Branch | Purpose |
|---|---|
| `master` | An exact mirror of the upstream Apolyton project. Never committed to directly. |
| `overhaul` | The overhaul itself. All finished work is merged here. |
| `fix/...`, `feature/...`, `docs/...` | One branch per change, merged into `overhaul` with a merge commit. |

To pull in upstream improvements:

```powershell
git fetch upstream
git switch master
git merge --ff-only upstream/master
git push origin master
git switch overhaul
git merge master
```

## Building on Windows

### One-time setup

1. **Visual Studio 2022 Community** with the *Desktop development with C++* workload, plus
   these individual components: *MSVC v141 – VS 2017 C++ x64/x86 build tools*,
   *Windows 10 SDK (10.0.19041.0)* and *Windows 11 SDK (10.0.22621.0)*.
2. **NASM.** Unzip `NASM/nasm-2.16.03-win64.zip` and copy `nasm.exe` and `ndisasm.exe`
   into `C:\Program Files\Microsoft Visual Studio\2022\Community\VC\`. Copy
   `NASM/nasm.props`, `nasm.targets` and `nasm.xml` into
   `...\2022\Community\MSBuild\Microsoft\VC\v170\BuildCustomizations\`. Both steps need
   administrator rights.
3. **`CDKDIR` environment variable**, set to this repository's `bin` folder, for example
   `C:\...\CCTP\bin`. Restart Visual Studio after setting it.
4. **A `tmp` folder** at the root of the drive that holds the repository, for example `C:\tmp`.

### Game data

Copy `ctp2_data`, `ctp2_program` and `Scenarios` from your installed game into the
repository **without overwriting existing files**, so the Apolyton versions win. For music,
copy `ctp2_program/ctp/music/*` to `ctp2_code/ctp/music/`.

These files are Activision's and must never be committed. They show up as untracked; list
them in `.git/info/exclude`, which is local to your machine. Run this **right after
copying**, before you create any files of your own, or it will hide those too:

```powershell
git ls-files --others --exclude-standard | Add-Content .git/info/exclude
```

### Build and run

Open `ctp2_code/ctp/civctp.sln`, choose **Final-SDL** and **x64**, and build. Or, from a
terminal:

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" ctp2_code\ctp\civctp.sln /m /p:Configuration=Final-SDL /p:Platform=x64
```

The game is built to `ctp2_code\ctp\x64\ctp2.exe`. Run it from that folder.

**Faster builds in a git worktree.** A new worktree has no build outputs, so the solution
first compiles every library (FFmpeg, anet, tiff, zlib, FreeType, map generators, the
database generator): 15 to 30 minutes. Once the main checkout has been built, copy its
library outputs instead and build only the game (about two minutes):

```powershell
py -3.13 -I tools/build/prime_worktree.py <worktree> --build --jobs 4
```

`--jobs` caps the parallel compiles. Build the whole solution instead when a branch changes
one of the libraries.

| Configuration | Use it for |
|---|---|
| `Final-SDL` | Playing; optimized. |
| `Debug-SDL` | Stepping through code; slow, with asserts and logging. |
| `Logging-SDL` | Optimized, with logging. Best for following what the AI is doing. |

The non-SDL configurations use the legacy DirectX renderer, which is kept only for reference.

For Linux, see the upstream [README](README.md#building-on-linux).

## Changes from upstream

| Change | Branch | Summary |
|---|---|---|
| Windows build fix | `fix/windows-build` | Builds succeed when the repository path contains spaces. Quoted the `flex`, `byacc` and `ctpdb` build steps; fixed FFmpeg's use of `max_align_t` under MSVC. |
| Project docs | `docs/project-docs` | This file and the [engine guide](doc/ENGINE.md). |
| Windows CI | `ci/windows-build` | GitHub Actions builds Final-SDL x64 with Visual Studio 2022 on every push and pull request. |
| Roadmap | `docs/roadmap` | The three-phase roadmap above. |
| List box crash | `fix/listbox-null-item` | Clicks that map to no list item are ignored instead of crashing (#402). |
| Revolt crash | `fix/revolt-ghost-unit` | Stale unit ids are purged from city cells on load and skipped when a city revolts (#480). |
| Music | `fix/ogg-music-tracks` | Ogg music plays the right tracks (Track02 to Track11), random order includes the last track, and a chosen track plays at once (#34, #458). |
| Sharp scaling | `feature/sharp-scaling` | `SharpScaling` and `IntegerScaling` options for crisp, whole-number scaling of the game image (for example 1920x1080 on a 4K screen). |
| HD UI tools | `feature/hd-ui-tools` | Tools that generate HD interface art from your own copy of the game, and the [high-resolution plan](doc/HIGHRES.md). |
| Scaling switches | `feature/widescreen-layout` | Sharp Scaling and Whole-Number Scaling switches on the Graphics options screen, applied at once. |
| UI scale | `feature/ui-scale`, `feature/ui-scale-text`, `feature/ui-scale-hd-art` | `UIScale=2`: the game renders at full resolution (for example 4K) with the interface laid out as at half that size, text drawn natively and HD art used where installed. See the [plan](doc/HIGHRES.md). |
| UI bugs | `fix/ui-bugs` | The AI waits while the diplomacy window shows the outcome of its talks with you (#245); an immediate message when you pirate your own import (#221); pact targets and turns left in the treaty tooltip (#231). |
| Cursor size | `feature/cursor-size` | `CursorScale`: the mouse cursor's size set apart from the interface's (normal, the original art; smaller, 75 %; larger, 150 %, resampled smoothly from the HD cursor art where installed), with a switch on the Graphics options screen that applies at once. |
| Skip intro | `feature/skip-intro` | `PlayIntroMovie`: a Play Intro Movie switch on the Graphics options screen; when off, the game starts straight at the main menu (as the `nointromovie` command line option does). Takes effect at the next start. |
| Map zoom | `feature/map-zoom` | Closer zoom levels (tiles up to 192 pixels); with `UIScale=2` the map draws at full resolution, keeping full detail when zoomed out. |
| Map controls | `feature/wheel-zoom`, `feature/smooth-pan`, `feature/mouse-options` | Smooth scrolling and dragging with the middle button; wheel zoom with a chosen key (or off); screen-edge scrolling can be turned off. |
| Sprite fixes | `fix/sprites` | The Nuke animates and turns while moving (#394); corrupt rows in a stock sprite are skipped (#454). |
| Interface polish | `feature/ui-polish` | Interface size switch, HD mouse cursors, a globe-artwork backdrop behind the menu screens. |
| Map labels | `feature/map-text` | City names and other map labels keep their interface size and stay crisp at every zoom level. |
| Interface QoL | `feature/science-econ`, `feature/tile-city-info`, `feature/army-select`, `fix/menubar-state` | Research goal path, franchise production, trade route list, worked-tile shading, army stack label, box selection with group moves and orders, menu bar fixes. |
| AI benchmark | `feature/ai-bench` | Command line options and scripts that let the AI play every civilisation and log statistics per turn, to measure AI changes. |
| Scenario tests | `feature/scenario-tests` | Tests that set up a situation with SLIC and check it in a few turns; city window happiness with one decimal (#389); Central Matter Decompiler (#236). |
| Rule bugs | `fix/bug-round-1` | #162, #212, #211, #117, #453, #73 and the unload capture regression, each with a scenario test. |
| Crash fixes | `feature/crash-report` | A rare crash when the animated busy cursor changed on two threads at once; crashes now leave `crash.dmp` and `crash-stack.txt` next to the game. |

## Credits and licence

- **Call to Power II** © 2000 Activision. The source code is used under Activision's
  source code licence; see [`EULA - Source Code for CTP2.md`](EULA%20-%20Source%20Code%20for%20CTP2.md).
  This project is not made or supported by Activision.
- The **Apolyton CTP2 Source Code Project** and its contributors, whose two decades of
  work this builds on.
- Bundled libraries (SDL2, FFmpeg, FreeType, zlib, libtiff, NASM) carry their own licences
  in `ctp2_code/libs/` and `NASM/`.
