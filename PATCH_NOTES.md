# Patch notes

Newest version first. Every build is kept in the [builds](builds) folder.

## 0.4 (24 December 2026)

First version of the stand-alone server. Test build.

**Works with:** multiplayer mod 0.4 and 0.4.1, and the game version built on 22 December 2026.

### New
- Runs as its own program. No player has to host, and the game does not have to be running on the server PC.
- Runs water, sand, fire, oil, acid and gas itself, using the game's own code, and sends the results to every player.
- Shares digging, building and falling structures, and sends all earlier changes to players who join later.
- Keeps one saved inventory per player.
- Keeps the time of day the same for everyone.
- Saves every minute and when you type `stop`, and carries on from there after a restart.
- Makes join links with a password in them. Players copy the link and press F8 in the game.
- Commands in the server window: `players`, `say`, `kick`, `save`, `links` and `stop`.
- Settings in `server.ini`: name, password, port, number of players (up to 32), how often it saves, and whether the server runs water, sand and fire.

### Known limits
- Tested only with simulated players so far, not in the real game.
- Not shared yet: dropped items, chests and other placed objects, animals, monsters and combat.
- Every player needs their own copy of the same world.
- The connection is not encrypted.
- After a game update, the server needs a new version to run water, sand and fire. Until then the players' PCs do it.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.4.zip](builds/0.4/LOTLServer-0.4.zip) | `f7e205297bc07cfebc8c4bf0369122c628bb7debd028cc0b3005ae66776ed82d` |
| LOTLServer.exe (inside the zip) | `deea1efbece4fc1c91c5b459f612f8568c0e1c0024e11aaf71501f88d624fc50` |

The [source code](source) builds the same `LOTLServer.exe`.
