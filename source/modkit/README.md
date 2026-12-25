# Mod Kit source code

The code of LOTL Mod Kit 1.0.

| Folder | What is in it |
| --- | --- |
| `app` | The program, in Go. It serves the window on this PC only and does everything with files. |
| `app/data` | Names, ID numbers and values of the game's items, recipes, creatures and so on, and the names of its classes and functions. |
| `ui` | The window, in JavaScript. |
| `lua/lotl.lua` | The commands mods can use. Every mod gets its own copy. |
| `lua/helper` | The small mod that connects the Mod Kit to the running game. |
| `lua/templates` | The examples under "New mod". |

## Build it
You need Go 1.27 and Node.js. Run `sh build.sh` in this folder. The result is identical to the `LOTLModKit.exe` in `modkit/1.0`.

The lists in `app/data` are facts about the game version built on 22 December 2026. There are no files, pictures, sounds or code from the game in here.
