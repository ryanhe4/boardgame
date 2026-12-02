# A fixed server delay for the Roll Gathering, not a wait on clients

At the start of each **Round** every **Leader** shows the **Roll Gathering**, which takes a few seconds, and a **Player** only sees their **Action Dice** once it is over. The first turn's 30-second timer must not run out while players are still watching it. So after the GameMode rolls the Round, it waits a fixed time, a server setting, before it starts the first turn. During that wait the new Round is already published but no Player is active and no action is accepted; clients start the scene when they see the new Round, not when the first turn starts. The rules never learn whether any client has finished the scene, so a slow, disconnected or late-joining client cannot stall the game, and a seed still replays the same game.

## Considered Options

- **Wait for every client to report the scene finished**: rejected. One stuck or disconnected client would hold up everyone, and the rules would depend on presentation, against how the board presentation works (#11).
- **No delay; the turn starts at once**: rejected. The first Player would lose part of their turn watching the scene, before they could even see their dice.

A **Bonus Lap** turn (once #42 plays it) works the same way: its Leader throws the one new Action Die where it stands, with no gathering, and the server holds that turn's timer for a separate, shorter fixed time.

## Consequences

- The delay should be about as long as the scene. If the montage or the teleport effects change length, the setting has to change with them by hand.
