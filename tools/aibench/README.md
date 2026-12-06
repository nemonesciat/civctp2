# AI benchmark

Lets the AI play every civilisation for a number of turns, logs statistics every
turn, and compares two sets of games, so that AI changes can be measured.

## Pieces

- **Game side** (`ctp2_code/ctp/aibench.cpp`): command line options, all off by
  default, so normal play is unaffected.

  | option | meaning |
  | --- | --- |
  | `-l<save>` | load a save at start (existing option, skips the shell and the intro) |
  | `aibench:<turns>` | make every player an AI, play `<turns>` turns, then exit |
  | `aibenchout:<file>` | CSV file (default `aibench.csv`); `<file>.log` gets a side log |
  | `aibenchseed:<n>` | reseed the random generator when the autoplay starts (see below) |
  | `aibenchnew:<seed>` | start a new game directly with a fixed random seed |
  | `aibenchplayers:<n>`, `aibenchmapsize:<0-3>` | new game settings (otherwise from `userprofile.txt`) |
  | `aibenchsave:<file>` | with `aibenchnew`: save at the first turn and exit (start positions) |
  | `aibenchwatch` | play animations instead of fast-forwarding (slower) |
  | `windowdisplay:<n>` | open the window on SDL display `<n>` (works without the benchmark too) |
  | `windowsize:<w>x<h>` | window size, the frame scaled into it (e.g. a 4K game on a smaller display) |
  | `framedump:<prefix>` | the Pause key saves the frame at its real resolution as `<prefix>NNN.bmp` |
  | `mapshots` | with `framedump`: a scripted tour of the map (every zoom level dumped, a tile picking check, a pan timing), then quit; log in `<prefix>log.txt` (see doc/HIGHRES.md, HD terrain) |
  | `uishots` | with `framedump`: frame dumps of the control panel with a unit selected and of Great Library pages (the unit, a building, a wonder, an advance), the city window and a message box, then quit; log in `<prefix>log.txt` (see doc/HIGHRES.md, HD map icons) |
  | `optionsshots[:click]` | with `framedump`: from the main menu opens Options and each of its screens and closes them, eight times, logging each step; `:click` clicks the buttons through SDL mouse events |
  | `menubarshots` | with `framedump` and a loaded game (`-lsaves/<save>.c2g`): clicks the top menu bar buttons through SDL mouse events (twice, then the map, then another button) and checks which menus are open; `result: N of M checks passed` in `<prefix>log.txt` |
  | `menushots` | with `framedump`: frame dumps of the main menu and of a message box over it, then quit (no save needed; add `nointromovie`); see doc/HIGHRES.md, Text |
  | `roundshots:<n>` | with `aibench` and `framedump`: every n-th round, hold the game and dump the frame as the game's own redraws left it, then again after a full redraw (`Refresh`); the two must be identical (checks `TiledMap::RedrawTile`, see doc/HIGHRES.md, HD terrain) |
  | `cursordump:<folder>` | save every mouse cursor at every size (`CursorScale` 75, 100, 150) as a BMP to `<folder>` (works without the benchmark too; see `doc/HIGHRES.md`) |

  The game finds `-l` and `-s` anywhere in its command line, so no other argument may
  contain them (the scripts check this). Use relative paths without spaces.

- **Bench folder** `ctp2_code/ctp/x64-bench/` (git-ignored via `.git/info/exclude`, only in
  the main checkout): `ctp2.exe`, the DLLs, its own `civpaths.txt` (base path `.`, so it has
  its own `userprofile.txt` and `save/` folder and never touches the normal game's settings)
  and a `userprofile.txt` set for benchmarking (windowed 1600x900, `UIScale=1`, no sound,
  movies or animations, `RunInBackground=Yes`, `AutoSave=No`, `DebugSlic=No`).
  `saves/` holds the start positions, `results/<label>/` the results.

- **Scripts** (Python 3, run with `py -3.13 -I`):
  - `make_starts.py` creates the start positions in `saves/` (default: six new games on
    small to gigantic maps with 6 or 8 players and fixed seeds, saved at turn 1).
  - `run.py` plays every start save `--repeats` times for `--turns` turns, `--jobs` games
    at once, and writes the CSVs plus `manifest.json` to `results/<label>/`.
  - `compare.py` prints a summary of one result set or the differences between two.

## Usage

After building, copy the new `ctp2.exe` from `ctp2_code/ctp/x64/` (of the checkout you
built) to the bench folder, then:

    py -3.13 -I tools/aibench/run.py --label mychange --turns 150 --repeats 20 --jobs 6
    py -3.13 -I tools/aibench/compare.py baseline mychange

Use the same `--turns` and `--repeats` as the result set you compare with. A 150 turn
game takes 10 to 40 seconds (more on bigger maps); 400 turns take one to six minutes.

Windows open on display 1 (`--display`, `-1` for the default placement) and do not take
the keyboard focus. The side log `<csv>.log` lists the displays SDL sees.

## What is logged

One CSV line per player (barbarians are player 0) at the start of every new round:
`turn` (game round), `rel_turn` (rounds played in this run), `player`, `civ`, `alive`,
`score` (the game's own score), `cities`, `population` (citizens), `advances` (known),
`gold`, `military` (`Player::GetMilitaryStrength`: attack + defence of units that can
attack), `units`, `units_lost` (units killed by another player since the start of the
run), `knowledge` (cost of the known advances), `land` (tiles owned), `turn_ms` (wall
clock time of the round). Eliminated civilisations keep a line with `alive=0`.

The side log records the settings, the displays, every intervention of the watchdog
(an AI turn started for the former human player of a loaded game, a turn ended by force
when nothing happened for two seconds, events that waited for user input) and the
total time.

## Reproducibility

Games are deterministic. The save holds the state of the game's random generator
(`g_rand`), game logic and AI draw only from it, and the benchmark's fast-forwarding
does not change outcomes (a game played with `aibenchwatch`, animations and all, gives
the same CSV apart from `turn_ms`). Playing the same save twice gives identical
results, and so does creating a start position twice with the same seed.

So that repeats mean something, `run.py` passes `aibenchseed:<r>` for repeat `r`: the
random generator is reseeded when the autoplay starts, each repeat is a different but
again reproducible game, and two result sets play the same variants. `compare.py`
therefore also reports a paired t (game by game); a change that does not affect the AI
gives exactly zero differences. `--no-reseed` replays the saves as they are.

Turn times are wall clock times and depend on the machine's load, including other
benchmark games running at the same time (`--jobs`); compare them only between runs
made the same way.

## Notes

- The former human player (player 1) starts with the human's starting gold; from the
  benchmark start it is an AI like the others, with the AI's difficulty bonuses.
- When a civilisation is destroyed its player slot can be taken by a new civilisation
  (for example from a revolt), so `civ` can change for a player within a game.
- The first turn of a loaded game: the former human player's AI planning and scheduler
  are started by the benchmark (logged as "starting an AI turn"); "ending turn ... by
  force" in a log means the AI did not finish a turn on its own, which is worth a look.
