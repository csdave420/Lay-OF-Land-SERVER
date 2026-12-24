# Lay of the Land dedicated server

A stand-alone multiplayer server for the game Lay of the Land. This is an unofficial fan project, not made or supported by the game's developer.

**Current version: 0.4 (test build)**

- [Download LOTLServer-0.4.zip](https://github.com/csdave420/Lay-OF-Land-SERVER/raw/main/builds/0.4/LOTLServer-0.4.zip)
- [Patch notes](PATCH_NOTES.md)
- [All builds](builds)
- [Source code](source)

## What you need
- Windows 10 or 11, 64-bit, with about 0.5 GB of free memory.
- Your own copy of the game. The server reads `LayOfTheLand-Win64-Shipping.exe` to run water, sand and fire. It does not start or change it.
- The multiplayer mod, version 0.4 or 0.4.1, on every player's PC. The mod is not in this repository.

## Start
1. Extract the zip and run `LOTLServer.exe`. Allow it through the Windows firewall if asked.
2. Copy one of the join links it shows. The password is in the link, so only give it to people you trust.
3. Join first yourself, with the right world loaded. The first player to join decides which world the server is for.
4. Everyone else loads a copy of the same world, copies the link and presses F8.

Friends outside your home need TCP port 27800 forwarded to the server PC, or a private network such as Tailscale. `README-SERVER.txt` in the zip covers this, the commands, the settings and backups.
