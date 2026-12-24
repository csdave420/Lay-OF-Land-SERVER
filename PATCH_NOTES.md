# Patch notes

Newest version first. Server builds are kept in the [builds](builds) folder and mod builds in the [mod](mod) folder.

## Server 0.5 (24 December 2026)

Test build. The server now gives the world to the players.

**Works with:** mod 0.5.0. Players with mod 0.4 or 0.4.1 can still join, but they need their own copy of the world. Made for the game version built on 22 December 2026.

### New
- The server keeps a copy of the world and sends it to players who don't have it. A new player presses F8 in the main menu and gets the world, about 60 MB for a normal one.
- It takes that copy from the first player who joins with the world loaded. Their game saves first.
- A download that breaks off continues where it stopped, also after a server restart.
- Playing goes on normally while the world is being sent.
- New command `newcopy`: takes a fresh copy of the world from a player who is online.
- `players` also shows whether the server has a copy.

### Good to know
- **Updating from 0.4:** replace `LOTLServer.exe` and keep your folders. The server asks the first player who has the world and mod 0.5.0 for a copy.
- New players get the copy plus every change to the ground since then. Chests, plants and other placed objects are as they were when the copy was taken.
- Tested only with simulated players so far, not in the real game.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.5.zip](builds/0.5/LOTLServer-0.5.zip) | `bb749fbcf0ac7034bb7cf2e4b17465129d83c0ff7c8ee3d20d5b73a5b1871428` |
| LOTLServer.exe (inside the zip) | `78586a3f7301aff66e69ee61464b12af462b2d74b96538953ad8ed54384d364f` |

The [source code](source) builds the same `LOTLServer.exe`.

## Mod 0.5.0 (24 December 2026)

Test build.

**Works with:** server 0.5 and 0.4, UE4SS v4.0.0, and players who have mod 0.4 or 0.4.1.

### New
- F8 works in the main menu. It gets the server's world if you don't have it, opens it and joins. After that, F8 opens the same world and rejoins.
- The world appears in your normal world list. Worlds you already have are never changed. If a name is taken, the new world gets "online" added to its name.
- You start with an empty inventory, not with a copy of someone else's. If the server has an inventory saved for you, you get that one.
- Messages and download progress are shown in the main menu.
- F6 stops a download, F8 continues it.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.5.0.zip](mod/0.5.0/LOTLMultiplayer-0.5.0.zip) | `132c008586aee43569b3fa35b0c747eb2a7fbe8c51264c2084ab9b95967defa3` |

## Mod 0.4.1 (24 December 2026)

Test build. First mod version in this repository.

**Works with:** server 0.4, UE4SS v4.0.0, and players who have mod 0.4.

### Fixed
- The game crashed at the main menu with UE4SS v4.0.0. UE4SS picked the wrong function in the game to hook. The mod now comes with a small file that points it to the right one. This fix hasn't been confirmed in the real game yet.
- With UE4SS v4.0.0, Ctrl+F8 (load your saved inventory) would have emptied your slots without putting the items back.
- If some saved items can't be put back, your saved copy on the server now stays as it was.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.4.1.zip](mod/0.4.1/LOTLMultiplayer-0.4.1.zip) | `8f667d876fb52e4e3a84cd644296b9be4017074a1fcaf7473badacd70be8ab82` |

## Server 0.4 (24 December 2026)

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

The source code of this version is in the [history](https://github.com/csdave420/Lay-OF-Land-SERVER/tree/1b15afbaf4ee928a1ac9c77eeb75035a009285ea/source).
