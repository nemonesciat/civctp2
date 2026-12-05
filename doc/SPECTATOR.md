# Spectator mode

Hand your civilisation to the AI, watch it play, and take it back whenever you like.

## Using it

| | |
| --- | --- |
| Start watching | Options screen (Esc): **Watch the AI**, or **Ctrl+O** |
| Take back control | the same button (now **Take back control**) or **Ctrl+O** again |
| Change the speed | **Shift+O** cycles the pause at each new round: none, 0.5 s, 1.5 s, 3 s |

- The AI is the game's normal AI, the same that plays the other civilisations, with the
  computer players' difficulty settings. Your cities, units and treasury stay yours; the
  AI simply makes the decisions.
- Starting during your turn: the AI takes over that turn at once.
- Taking back control happens at the start of the next round, before anybody moves, so
  you get a whole turn of your own. Pressing the key again before then cancels it (the
  button then reads **Keep watching**).
- The pause at each new round is the `SpectatorDelay` setting in `userprofile.txt`
  (milliseconds, default 500).
- Single player games only (not network, hotseat or e-mail games).
- The keys can be changed in `userkeymap.txt` (`SPECTATOR`, `SPECTATOR_SPEED`). An older
  `userkeymap.txt` without them gets the default keys if those are free.

## How it works

`ctp2_code/ctp/spectator.cpp` uses the means of the AI benchmark (`tools/aibench`): the
player becomes a robot (`PLAYER_TYPE_ROBOT`), the AI is allowed to end the stop player's
turn, an AI turn is started for the turn in progress, each new round is held by pausing
the event manager, and a watchdog ends a turn the AI does not finish. Handing back sets
the player human again in `NewTurnCount::StartNewYear`, before the first player of the
new round moves. A game saved while watching is saved with the player human, as if control
had been taken back; the spectator mode itself is not saved.

## Testing

    ctp2.exe -lsave/<game>.c2g spectatortest:3

loads the save, lets the AI play three rounds for the player, takes back control and
checks that the game then waits in the player's turn, with the player human again. The
window stays hidden; the result goes to `spectatortest.txt` (exit code 0 if it passed).
