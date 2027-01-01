# Server source code

The Mod Kit is in [its own repository](https://github.com/csdave420/LOTLModKit). The file that updates the mod is in [updater](updater).

The code of server version 0.12.1. The parts that only the mod needs are from mod 0.12.2.

| File | What it does |
| --- | --- |
| `lotl_net.cpp` | Players, messages and inventories. The file to compile; it includes the others. |
| `server.inc` | The server program: settings, connections, commands and saving. |
| `engine.inc` | Runs water, sand and fire using the game's exe, which it only reads. |
| `sim.inc` | Sends water, sand and fire to the players. |
| `world.inc` | Digging, building and falling structures. |
| `items.inc` | The list of dropped and placed things, furniture and barrels, area by area. |
| `throws.inc` | Bombs, molotovs, gas bombs and webs: passes on where they fly, and lets each one go off once. |
| `flying.inc` | Notices in the game that something was thrown. Only the mod needs it. |
| `props.inc` | Builds and reads furniture, crates, barrels and the bits that break off them, inside the game. Only the mod needs it. |
| `movers.inc` | The list of animals, monsters and felled trees, and which game runs each of them. |
| `calc.inc` | The server's own game: whom it looks after, and passing on the damage and attacks it works out. |
| `worldcopy.inc` | Takes in a copy of the world, keeps it and sends it to new players. |
| `tcp.inc` | The network connection and the password check. |
| `servermode.cpp` | Lets the server's own game run without a graphics card. Part of the mod, `servermode.dll`. |
| `server-game/RUN-SERVER-GAME.bat` | Starts the server's own game hidden and keeps it running. It comes with the mod. |

The multiplayer mod uses the same files, so they also contain code that only the mod needs. Those parts are left out when `LOTL_SERVER` is set. The mod itself can't be built from this folder.

## Build it
You need Python. Run these commands in this folder. They were tested on Linux and should work the same on Windows:

```
python -m pip install ziglang==0.17.1
python -m ziglang c++ -target x86_64-windows-gnu -std=c++17 -O2 -s -DLOTL_SERVER -o LOTLServer.exe lotl_net.cpp -lws2_32 -liphlpapi -lwinmm -ladvapi32
```

With this version of ziglang, the result was identical to the `LOTLServer.exe` in `builds/0.12.1`.

The code contains nothing copied from the game. It holds addresses that match one version of the game, so it needs changes after a game update.
