# Lay of the Land dedicated server

A stand-alone multiplayer server for the game Lay of the Land. This is an unofficial fan project, not made or supported by the game's developer.

**This is a test build.** Back up your saves before you use it.

[Patch notes](PATCH_NOTES.md) · [All server builds](builds) · [All mod builds](mod) · [All Mod Kit builds](modkit) · [Source code](source)

**Want to make your own mods?** Get the [Mod Kit](#make-your-own-mods).

## Where to get everything

| What | Who needs it | Where to get it |
| --- | --- | --- |
| Server 0.6 | The PC that runs the server | [LOTLServer-0.6.zip](https://github.com/csdave420/Lay-OF-Land-SERVER/raw/main/builds/0.6/LOTLServer-0.6.zip) |
| Multiplayer mod 0.6.1 | Every player | [LOTLMultiplayer-0.6.1.zip](https://github.com/csdave420/Lay-OF-Land-SERVER/raw/main/mod/0.6.1/LOTLMultiplayer-0.6.1.zip) |
| Updater with mod 0.6.1 in it | Players who have an older mod | [LOTL-Update-0.6.1.zip](https://github.com/csdave420/Lay-OF-Land-SERVER/raw/main/mod/0.6.1/LOTL-Update-0.6.1.zip) |
| UE4SS v4.0.0, which loads the mod | Every player | [UE4SS_v4.0.0.zip](https://github.com/UE4SS-RE/RE-UE4SS/releases/download/v4.0.0/UE4SS_v4.0.0.zip) from its [official release page](https://github.com/UE4SS-RE/RE-UE4SS/releases/tag/v4.0.0) |
| Lay of the Land | Every player | Your own copy from [Steam](https://store.steampowered.com/app/2776090) |
| `LayOfTheLand-Win64-Shipping.exe` | The PC that runs the server | Your own copy of the game (see below) |
| The world | Every player | The server sends it. Only the first player needs to have it already |

### The game file the server needs
The server reads `LayOfTheLand-Win64-Shipping.exe` to run water, sand and fire. It does not start or change it. The file belongs to the game's developer, so it is not in this repository. Please don't upload it anywhere or pass it on.

- **Game installed on the server PC:** nothing to do. The server finds the file by itself.
- **Game not installed there:** copy that one file from your own game and put it next to `LOTLServer.exe`. It is in `steamapps\common\Lay of the Land\LayOfTheLand\Binaries\Win64`.

Server 0.6 is made for the game version built on 22 December 2026. With another version, or without the file, the players' PCs run water, sand and fire instead.

## Make your own mods
**LOTL Mod Kit** is a Windows program for making, testing and sharing mods for the game: [LOTLModKit-1.0.zip](https://github.com/csdave420/Lay-OF-Land-SERVER/raw/main/modkit/1.0/LOTLModKit-1.0.zip). It is separate from the server, and you don't need it to play.

- Change items, recipes, creatures, loot, spells, the player and the world without code. A running game follows within a second or two.
- Write Lua scripts with ready-made examples and simple commands such as `lotl.give("Rope", 5)`.
- Look up every item, creature, class and function by name.
- Turn mods on and off, install them from a zip, and pack your own to share.

Extract the zip, run `LOTLModKit.exe` and follow the page "Set up". This is a first test build: it was tested with a stand-in for the game, not in the real game yet. Back up your saves first. Windows may warn that the program is not signed.

## Set up each player's PC
1. Open the game's folder: `steamapps\common\Lay of the Land\LayOfTheLand\Binaries\Win64`.
2. Extract `UE4SS_v4.0.0.zip` into it. `dwmapi.dll` must end up next to `LayOfTheLand-Win64-Shipping.exe`.
3. Extract `LOTLMultiplayer-0.6.1.zip` into the same folder and let Windows merge the `ue4ss` folders.

### Update the mod
Everyone who plays together needs the same mod version. Someone with mod 0.5 or older can join, but doesn't share dropped and placed things.

1. Close the game.
2. Extract `LOTL-Update-0.6.1.zip` into a folder and double-click `UPDATE-MOD.bat`. If Windows warns about it, click "More info", then "Run anyway".

It finds the game, removes the old mod files and puts the new ones in. Your player key, server link and saved inventories are kept. For later versions, put the new `LOTLMultiplayer-….zip` next to `UPDATE-MOD.bat` and run it again.

## Start the server
1. Extract `LOTLServer-0.6.zip` and run `LOTLServer.exe`. Allow it through the Windows firewall if asked.
2. Copy one of the join links it shows. The password is in the link, so only give it to people you trust.
3. Join first yourself: load the right world, then press F8. The first player to join decides which world the server is for. Wait until the server says `got a copy of the world`.
4. Everyone else copies the link and presses F8 in the game's main menu. They get the world from the server, it opens, and they join.

Friends outside your home need TCP port 27800 forwarded to the server PC, or a private network such as Tailscale. `README-SERVER.txt` in the zip covers this, the commands, the settings and backups.
