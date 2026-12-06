# Scenario tests

Reproduce a game rule bug in one to three turns from a situation set up on
purpose, instead of playing hundreds of turns until it happens. A test is a
SLIC script: it sets up the situation in a small saved game, the AI plays a
few rounds, and the script checks the result.

## Running

    py -3.13 -I tools/scentest/run.py                       # every test in tests/
    py -3.13 -I tools/scentest/run.py war_discontent_display --exe ctp2-scen.exe -v

`run.py` uses the AI benchmark folder `ctp2_code/ctp/x64-bench/` (see
`tools/aibench/README.md`; `--bench` for another one) and its `ctp2.exe`
(`--exe` for another executable in that folder). It copies each test to
`<bench>/scentest/`, plays it from the start save and prints a table:

    test                        result   pass  fail   secs
    harness_selftest            PASS        6     0      5
    war_discontent_display      PASS        5     0      5
    wonder_building_everywhere  PASS        8     0      3

with the FAIL and ERROR lines of failed tests (`-v`: all lines). The script
exits with 0 only if every test passed. Options: `--turns` (rounds a test may
play, default 10), `--timeout` (seconds per test, default 300), `--jobs` (1 or
2 tests at once), `--display` (SDL display for the windows, default 1, `-1` for
the default placement), `--watch` (animations).

The start save, `<bench>/saves/scentest_small3.c2g`, is created on the first
run (or with `--remake-save`): a new game on a small map with two
civilisations and the barbarians and a fixed seed, saved at the first turn, so
player 1 (the former human) has its settlers and no city yet. Saves are not
committed; the same seed gives the same save. `--save`, `--seed`, `--players`
and `--mapsize` choose another one.

### From a git worktree

The main bench folder reads the main checkout's `ctp2_data`, so a data change
made in a worktree (e.g. `Wonder.txt`) is not seen there. `make_bench.py`
creates `ctp2_code/ctp/x64-bench/` in the worktree (git-ignored): the DLLs,
settings and scenario test saves of the main bench, the given executable as
`ctp2.exe`, the main checkout's data as the base and the worktree's
`ctp2_data` on top of it (`RuleSets` in its `userprofile.txt`):

    py -3.13 -I tools/scentest/make_bench.py --exe ctp2_code/ctp/x64/ctp2.exe
    py -3.13 -I tools/scentest/run.py --bench ctp2_code/ctp/x64-bench

Code changes alone can use the main bench with a copy of the executable
under another name (`--exe`).

Features only mods use need data the game does not have: `--units-flag
UNIT_X:Flag` (repeatable) gives the bench its own `Units.txt` in which the
unit type has the flag, e.g. `--units-flag UNIT_WARRIOR:CanCaptureTile` for
`pillage_capture_tile`. Tests that need it say so and check it.

## Game options

The game side is part of the AI benchmark mode (`ctp2_code/ctp/aibench.cpp`):

    ctp2.exe -lsaves/scentest_small3.c2g scentest:scentest/mytest.slc scentestout:scentest/mytest.txt aibench:10 windowdisplay:1

| option | meaning |
| --- | --- |
| `scentest:<file.slc>` | load the SLIC file with the game's scripts and run it (with `-l<save>`) |
| `scentestout:<file>` | result file (default `scentest.txt`); `<file>.log` gets a side log |
| `aibench:<n>` | rounds the test may play (default 10); a test that has not called `TestFinish()` by then fails; `run.py` gives a test more when its script has a line `// scentest-turns: <n>`, and passes the game options of a line `// scentest-options: <option> ...` |

Paths are relative to the bench folder (the game's working directory) and must
not contain spaces, `-l` or `-s` (the game finds `-l` and `-s` anywhere in its
command line); name tests with letters, digits and `_`.

After the save is loaded, the game's scripts are compiled again together with
the test script, every player becomes an AI (as in the benchmark), and the
script's `TestSetup()` (required) runs, before player 1 moves. At the start of each new
round (all players have moved) `TestTurn(<n>)` runs, `n` being the rounds
played (1, 2, ...; once per round, also when a player is out of the game). The test may also use event handlers (`HandleEvent`).

The exit code is 0 if all checks passed, 1 if a check failed, 2 on an error:
the script did not compile, a SLIC function failed at run time (wrong
arguments and the like; these are reported instead of being ignored), the
test made no check or did not finish. A crash ends the game with exit code
-1 (4294967295) and no RESULT line (`run.py` shows ERROR); `crash-stack.txt`
and `crash.dmp` in the bench folder tell where (the stack has function names
and lines when `ctp2.pdb` is found).

A player that is out of the game (no cities left) is logged in the side log
(`player 2 is out of the game (round 2, game over reason 1, by player 1)`).
This includes player 1, the former human player: in a normal game it is the
defeat, in the benchmark and the tests the other players play on; a player 1
that conquers the world (the last civilisation) plays on as well. Not every
SLIC function checks for a player out of the game (`AtWarWith` crashed):
check `IsPlayerAlive(player)` before passing one.

## Writing a test

A test is `tests/<name>.slc`:

    // A city gets the building of a wonder
    city_t CITY;

    void_f TestSetup()
    {
        unit_t settler;
        GetUnitByIndex(1, 0, settler);                  // player 1's settlers
        CreateCity(1, settler.location, 0, CITY);       // a city where they stand
        Event:CreateWonder(CITY, WonderDB(WONDER_INTERNET));
    }

    void_f TestTurn(int_t round)
    {
        TestCheck(CityHasBuilding(CITY, "IMPROVE_COMPUTER_CENTER"), "round %d: city has a Computer Center", round);
        TestFinish();
    }

Test functions:

| function | |
| --- | --- |
| `TestLog(text, int...)` | write a LOG line; each `%d` in text takes the next argument |
| `TestCheck(condition, text, int...)` | write a PASS or FAIL line; returns the condition |
| `TestFinish()` | the test is done: the game ends with the result |
| `TestCityHappiness(city, shown)` | the city's happiness in hundredths: `shown` 0 the game's value, 1 what the city window shows |
| `TestCityHappinessReason(city, "HAPPY_REASON_...", mode)` | one entry of the city's happiness list, by its string id (see `HappyTracker::RefreshStringIds`): mode 0 the game's value, 1 the value the city window shows (0 if not listed), in hundredths; 2: 1 if listed |
| `TestMessageCount(player, "segment")` | the number of messages the player has from the messagebox or alertbox of that name in the game's scripts, e.g. `"42UnitExpelled"` (robot players get no messages: make the player human with `DetachRobot`) |
| `TestSetAgreement(sender, receiver, PROPOSAL_...[, value])` | make an agreement between two players as an accepted proposal does, e.g. `PROPOSAL_TREATY_TRADE_PACT`; `value`: the agreed pollution level or percent; check agreements with `HasAgreement(player, foreigner, PROPOSAL_...)` |
| `TestAgreementTargets(player, visiblePlayer)` | write the tooltip of the treaty icons (agreed targets, turns left) as a LOG line; 1 if there is one |
| `TestAchievement(which, reload)` | 1 if achievement `which` (0 first water city, 1 first space city) was reached; `reload` 1: first replace the achievements by those a loaded game gets |
| `TestMessages(player, "name")` | how often the message (messagebox) `name` was sent to the player since the test started |
| `TestTraderUnits(player)` | the player's number of trader units (caravans) |
| `TestTradeRoute(city, index, what)` | the index-th trade route from the city: what 0 its cost, 1 the player pirating it (-1: none), 2 the tiles of its path; -1 if there is no such route |
| `TestTradeRouteTile(city, index, n, location)` | sets location to the n-th tile of the route's path (0: the source city); 1 on success |
| `TestTradeRouteCancel(city, index)` | the owner cancels the route, as in the trade manager; 1 on success |
| `TestPlayerInfo(player, what)` | a value of the player, for AI tests: 0 the advance researched, 1 science tax in percent, 2 units, 3 military readiness, 4 stored public works, 5 settler units, 6 trade routes, 7 gold income of the last turn, 8 cities, 9 land tiles explored, 10 settle targets (`player[0].researching` has no number) |
| `TestCityInfo(city, what)` | a value of the city: 0 category of the build queue head (-1 empty, 1 unit, 3 building, 9 wonder), 1 its type, 2 net production, 3 food surplus, 4 net gold, 5 science, 6 citizens |
| `TestSettleValue(location)` | the AI's value of a city site there (`SettleMap`, computed now from the map; the strategies settle above `MinSettleScore`, 600) |

The result file has one line per log, check and error, with the round:

    SCENTEST scentest/war_discontent_display.slc
    LOG   round 0: government 10: WarDiscontentMaxUnits 5, WarDiscontentPerUnit 50/100
    PASS  round 2: the city window shows War Discontent's value: shown -50/100, value -50/100
    RESULT PASS (5 passed, 0 failed, 0 errors)

Setting up: the game's SLIC functions do most of it, for example `CreateCity`,
`CreateUnit`, `KillUnit`, `CreateBuilding`, `GrantAdvance`, `AddGold`,
`AddPops`, `DeclareWar`, `DetachRobot` (the player is human again: its turns
end on their own and nothing moves its units) and `Event:<event>(...)` for any
game event (`Event:CreateWonder(city, wonder)` is what a completed build queue
item does). Things to keep in mind:

- Do not depend on the map: start from a unit's location (player 1's settlers)
  and let `CreateCity`/`CreateUnit` pick tiles at a distance from it.
  `CreateCity(player, location, distance, city)` and
  `CreateUnit(player, type, location, distance, unit)` return 1 on success.
- AI players act in their turns (they may move units, sell buildings, settle
  cities); make the test player human with `DetachRobot` when its units must
  stay put, give it gold with `AddGold` against upkeep.
- Some rules differ for AI players, e.g. war discontent applies to human
  players only.
- Values computed at the beginning of a player's turn (happiness, war
  discontent, ...) reflect a change made in `TestSetup` only at the next
  round: check them in `TestTurn(2)` rather than `TestTurn(1)`.
- `player[0] = <index>;` selects a player for the `player[0].cities`,
  `player[0].units`, `player[0].govttype` builtins. Database values are
  available as `GovernmentDB(gov).WarDiscontentPerUnit` (decimals times 100).
- SLIC has no `else if`: write `} else { if (...) { ... } }`.
- A test should prove itself: check the setup (`setup: ...` checks) and, where
  possible, a control case that works, so that a failure points at the bug.

## AI tests

The `ai_*` tests check AI decisions with a clear right answer, set up so that
the map does not matter: the AI trades with few goods, takes an undefended
city next to its army, defends a threatened city, settles its settlers, puts
a big treasury and public works to use, does not attack a fortress with a
warrior, puts a full treasury into research, and ends piracy on its routes
(cancelling the route, or killing the pirate next to its city), and does not
pay war readiness in peacetime.
A FAIL is a gap of the AI, not of the harness: on the overhaul of December
2026, `ai_trade_route_few_goods`, `ai_science_rich`, `ai_attack_pirate`,
`ai_readiness_at_peace` and `ai_settle_second_city` fail (the first two have fixes on their own
branches). `probes/probe_early_game.slc`
is not a test: run on a benchmark start save, it logs every few rounds what
each AI civilisation builds, produces and researches:

    py -3.13 -I tools/scentest/run.py tools/scentest/probes/probe_early_game.slc --save start1_medium8 --turns 102
