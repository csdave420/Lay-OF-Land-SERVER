# Lay of the Land dedicated server

A stand-alone multiplayer server for the game Lay of the Land. This is an unofficial fan project, not made or supported by the game's developer.

**This is a test build.** Back up your saves before you use it.

[Patch notes](PATCH_NOTES.md) · [All server builds](builds) · [All mod builds](mod) · [Source code](source)

**Want to make your own mods?** Get the [Mod Kit](https://github.com/csdave420/LOTLModKit).

## Where to get everything

| What | Who needs it | Where to get it |
| --- | --- | --- |
| Server 0.12.1 | The PC that runs the server | [LOTLServer-0.12.1.zip](https://github.com/csdave420/Lay-OF-Land-SERVER/raw/main/builds/0.12.1/LOTLServer-0.12.1.zip) |
| Multiplayer mod 0.12.1 | Every player | [LOTLMultiplayer-0.12.1.zip](https://github.com/csdave420/Lay-OF-Land-SERVER/raw/main/mod/0.12.1/LOTLMultiplayer-0.12.1.zip) |
| Updater with mod 0.12.1 in it | Players who have an older mod | [LOTL-Update-0.12.1.zip](https://github.com/csdave420/Lay-OF-Land-SERVER/raw/main/mod/0.12.1/LOTL-Update-0.12.1.zip) |
| UE4SS v4.0.0, which loads the mod | Every player | [UE4SS_v4.0.0.zip](https://github.com/UE4SS-RE/RE-UE4SS/releases/download/v4.0.0/UE4SS_v4.0.0.zip) from its [official release page](https://github.com/UE4SS-RE/RE-UE4SS/releases/tag/v4.0.0) |
| Lay of the Land | Every player | Your own copy from [Steam](https://store.steampowered.com/app/2776090) |
| `LayOfTheLand-Win64-Shipping.exe` | The PC that runs the server | Your own copy of the game (see below) |
| The world | Every player | The server sends it. Only the first player needs to have it already |

### The game file the server needs
The server reads `LayOfTheLand-Win64-Shipping.exe` to run water, sand and fire. It does not start or change it. The file belongs to the game's developer, so it is not in this repository. Please don't upload it anywhere or pass it on.

- **Game installed on the server PC:** nothing to do. The server finds the file by itself.
- **Game not installed there:** copy that one file from your own game and put it next to `LOTLServer.exe`. It is in `steamapps\common\Lay of the Land\LayOfTheLand\Binaries\Win64`.

Server 0.12.1 is made for the game version built on 22 December 2026. With another version, or without the file, the players' PCs run water, sand and fire instead.

## Make your own mods
**LOTL Mod Kit** is a Windows program for making, testing and sharing mods for the game, with or without code. It has its own repository: [github.com/csdave420/LOTLModKit](https://github.com/csdave420/LOTLModKit). It is separate from the server, and you don't need it to play.

## Set up each player's PC
1. Open the game's folder: `steamapps\common\Lay of the Land\LayOfTheLand\Binaries\Win64`.
2. Extract `UE4SS_v4.0.0.zip` into it. `dwmapi.dll` must end up next to `LayOfTheLand-Win64-Shipping.exe`.
3. Extract `LOTLMultiplayer-0.12.1.zip` into the same folder and let Windows merge the `ue4ss` folders.

### Update the mod
Everyone who plays together needs the same mod version. Someone with an older one can join, but does not share everything with the others. With 0.6.3 or older, dropped items go missing.

1. Close the game.
2. Extract `LOTL-Update-0.12.1.zip` into a folder and double-click `UPDATE-MOD.bat`. If Windows warns about it, click "More info", then "Run anyway".

It finds the game, removes the old mod files and puts the new ones in. Your player key, server link and saved inventories are kept. For later versions, put the new `LOTLMultiplayer-….zip` next to `UPDATE-MOD.bat` and run it again.

## Start the server
1. Extract `LOTLServer-0.12.1.zip` and run `LOTLServer.exe`. Allow it through the Windows firewall if asked.
2. Copy one of the join links it shows. The password is in the link, so only give it to people you trust.
3. Join first yourself: load the right world, then press F8. The first player to join decides which world the server is for. Wait until the server says `got a copy of the world`.
4. Everyone else copies the link and presses F8 in the game's main menu. They get the world from the server, it opens, and they join.

**Chat:** press T in the game, type, and press Enter. Messages show at the bottom left. The server window shows them too, and `say <text>` there answers. The server keeps the messages in `server_log.txt`.

Friends outside your home need TCP port 27800 forwarded to the server PC, or a private network such as Tailscale. `README-SERVER.txt` in the zip covers this, the commands, the settings and backups.

## Let the server work out everything
The server itself works out digging, building, water, sand and fire. Animals, monsters, trees, bombs and explosions need the real game. The server can have one of its own: a hidden copy of Lay of the Land that does this for everybody, while the players' games only show the result. Nobody plays in it and nobody sees it. Without it, the players' games share that work.

**What it needs:** a Windows 10 or 11 PC with about 12 GB of free memory. A graphics card is not needed. It can be the server PC or another one, for example when the server runs in AMP on Linux. It also needs Steam, signed in with an account of its own that owns the game, because an account can only run one game at a time.

1. On that PC, install the game, UE4SS and the mod, as in [Set up each player's PC](#set-up-each-players-pc).
2. Start the server once. It writes `SERVER_GAME_LINK.txt` next to `LOTLServer.exe`. The server must already have a world.
3. On the PC for the hidden game, double-click `RUN-SERVER-GAME.bat` in `LayOfTheLand\Binaries\Win64\ue4ss\Mods\LOTLMultiplayer` and paste a link from that file. If the addresses in it don't fit, put in the one that other PCs use for the server.
4. Leave the window open. It starts the game again if it ends. Press S in it to stop.

The server's log says `the server's own game is here` when it works. It looks after up to four players. With more, the others' games do the work around themselves. Keep the link private: whoever has it can act as the server's game.

## Run it in AMP
[AMP](https://cubecoders.com/AMP) is a web panel for game servers. This repository has a template for it, for AMP on Windows and on Linux. On Linux the server runs in Wine, so let AMP put the instance in a container, or install Wine yourself.

The template is new. It has been installed, started and restarted in AMP 2.8 on Ubuntu. AMP on Windows and the Steam download below have not been tried yet.

1. In AMP, open Configuration > Instance Deployment. Under Configuration Repositories, add `csdave420/Lay-OF-Land-SERVER:main`, then click Fetch Latest.
2. Create an instance and choose **Lay of the Land**. AMP may list it as "csdave420 / Lay of the Land".
3. Open the instance, click Update, then Start. Change the settings after this first start, because the server makes its own `server.ini` then, with a random password, and AMP takes over its values.
4. Copy the join link from the console, or from Join Link on the status page, and put your address in it. The password is in the link, so only give it to people you trust.
5. Join first yourself, as in step 3 of [Start the server](#start-the-server).

**Update the server:** stop it, make a copy of the `world` and `inventories` folders with the File Manager, click Update, then Start. With "Latest version" set in the instance's Updates settings, AMP gets the newest build from here. Your world, inventories and settings stay.

**Chat:** the console shows what players write. Type `say` and your message there to answer.

**Water, sand and fire:** the server still needs `LayOfTheLand-Win64-Shipping.exe` from your own copy of the game. Do one of these:
- Upload it with the instance's File Manager, next to `LOTLServer.exe`, then restart the server.
- Turn on Download Game File from Steam in the instance's Updates settings and update again. AMP then asks for a Steam login that owns the game and downloads all of it, about 3 GB.

**Move an existing server into AMP:** stop both servers and copy your `world` and `inventories` folders to where `LOTLServer.exe` is in the instance's File Manager. Set the same password in AMP if you want the old join links to keep working.

Change the settings in AMP, not in `server.ini`, because AMP writes that file.
