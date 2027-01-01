# Patch notes

Newest version first. Server builds are kept in the [builds](builds) folder and mod builds in the [mod](mod) folder. The Mod Kit is in [its own repository](https://github.com/csdave420/LOTLModKit).

## Mod 0.12.2 (31 December 2026)

Test build. **Furniture, crates and barrels are now really shared.** Everyone who plays together should update.

**Works with:** server 0.12.1 (nothing to change there), UE4SS v4.0.0.

### Fixed
- **Placed barrels and other furniture never showed up for other players.** This never worked in the real game, although the notes since 0.9.0 said it did. Before the mod touches a thing, it checks that it really is furniture. It compared it with the functions of the world instead of those of furniture, so it turned down every single piece. The tests had the same mistake in them, so they passed.
- With that, these work for the first time as well: pushing and carrying furniture, damage that everyone sees, large bits that break off, and **barrels that hurt everyone near**.
- **Leaves stayed on a felled tree for the other players** when somebody's last blow took them off.
- **Only with the server's own game:** furniture close to a player could hurt that player again and again.

### What the trial in the real game showed
A test server, one real game and three robot players:
- A gunpowder barrel placed by hand in the real game appeared for all three others. One placed by another player appeared in the real game, with exactly as many blocks.
- All 84 kinds of furniture, crates and barrels could be built for another player. On solid ground, nothing fell through it.
- Pushing worked in both directions. Barrels blew up in both directions, and a player next to one took the full 250 damage.
- After explosions, damaged pieces and broken-off bits were built again from their description. 45 of 48 had exactly as many blocks. The other three were descriptions of several barrels that blew up at the same moment, which the mod had counted as one.
- Whole pieces that another player damaged lost exactly the same blocks in the real game, four out of four.

### Not seen in the real game yet
- The leaves. The trial found a tree, but the game only drops the leaves after blows with an axe, and the robots don't have one.
- Two real players with this version.

### Good to know
- **The first time you join with this version**, each player's furniture is added to the shared world. A barrel that only you could see until now appears for the others too. If both of you placed the same thing because it seemed to be missing, there are two of them.
- A player who still has 0.12.1 or older can join, but sees no shared furniture, and nobody sees theirs.
- To go back, install mod 0.12.1 with the updater. The saved world has not changed.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.12.2.zip](mod/0.12.2/LOTLMultiplayer-0.12.2.zip) | `4826acb9e958e0be3365a4c2618d0dc931860bb075a3c697d90ec259573a2516` |
| [LOTL-Update-0.12.2.zip](mod/0.12.2/LOTL-Update-0.12.2.zip), the updater with this mod in it | `b08bd08ed41fb757926fc4381d0a0e3744b86bc26a1ea081dd1894a869163ee5` |

## Server 0.12.1 and mod 0.12.1 (30 December 2026)

Test build. Two fixes, both found in a trial with the real game: a test server, the server's own game, and four robot players that walked around, were attacked and threw bombs. The same trial passed after the fixes, **with and without a graphics card**.

**Update the server and the mod on every PC**, the one with the hidden game too.

**Works with:** UE4SS v4.0.0. A player or server that still has 0.12.0 can stay in, with the fault described first below.

### Fixed
- **Sometimes nothing was shared after joining.** Now and then a player's first messages reached the server a moment too early and were thrown away. Until that player joined again, animals, furniture and bombs were not shared with them, the server's own game did not look after them, and their log said "The server is older than version 0.11.0". It could happen at any join, by chance.
- **The server's own game crashed at night without a graphics card**, because of the fireflies, and again each time it was started. The sounds near flowing water would have done the same. Without a graphics card it now leaves out both, since nobody sees or hears them there.

### Also changed
- Without a graphics card, particle effects that never end are cleared away every few minutes, so the memory in use doesn't grow. The five-minute line in `multiplayer_log.txt` says how many.

### What the trial showed
- The hidden game looked after all four players at once, close together and up to about 700 metres apart, by day and by night.
- Monsters went for every player. All 339 blows were worked out in the hidden game, and each one reached the right player.
- All 44 bombs, molotovs and gas bombs went off once for everybody, most of them thrown by mummies.
- With nobody online it stood still. After it was closed by force, the players' games took over within a second, and it was back at work after less than a minute.
- It ran at about 30 frames a second and used up to 11 GB of memory. 12 GB free is still a good rule.

### Not tried in the real game with several people yet
- Shared furniture, crates and barrels, and the bits that break off them. The robots can't build real furniture.
- How it looks and feels for real players.

### Good to know
- Make a copy of the server's `world` and `inventories` folders before you update. The saved world itself has not changed, so you can go back to 0.12.0.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.12.1.zip](builds/0.12.1/LOTLServer-0.12.1.zip) | `077a91d31b2bdb1004ef6bead9515c9a7ccaeced1d44da7764a21a03decba33b` |
| [LOTLMultiplayer-0.12.1.zip](mod/0.12.1/LOTLMultiplayer-0.12.1.zip) | `024d17d6c53597b63c1cf32bdb5af558b0c151813ae158dc9ad70cb97daa730c` |
| [LOTL-Update-0.12.1.zip](mod/0.12.1/LOTL-Update-0.12.1.zip), the updater with this mod in it | `6942d6bf99995079eaec2162cb81411ad3dd239d91e59924c6b1a9b4cffa6ad9` |

## Server 0.12.0 and mod 0.12.0 (29 December 2026)

Test build. **The server can now have the real game working for it.** A hidden copy of Lay of the Land joins the server, works out animals, monsters, trees, bombs and explosions, and the players' games only show the result.

A long test run of the hidden game alone passed in the real game, with and without a graphics card. Playing together on a server with it has only been tested in a stand-in for the game so far.

**Works with:** UE4SS v4.0.0. The hidden game needs server 0.12.0 and mod 0.12.0. Players need mod 0.12.0 to be looked after by it. Someone with an older mod can still join, and their own game goes on working things out around them as before. Without a hidden game, everything works as in 0.11.0.

### New: the server's own game
- **Animals and monsters** live and think in the hidden game. They go for every player it looks after, not only for one of them.
- **Everyone sees monsters strike and shoot.** Before, only the player whose game ran the monster saw that.
- **Damage from monsters, arrows and explosions** is worked out there and sent to the player. Armour and shields still count in the player's own game. Poison and the like come along too.
- **Felled trees and other loose pieces** fall there, and end up in the same place for all.
- **Bombs, molotovs and gas bombs** are handed over to it as soon as they are thrown, and go off there.
- **Up to four players** are looked after, however far apart they are. With more, the others' games do the work around themselves.
- **Nobody sees it and it takes no player's place.** With nobody online it stands still, and so does the clock.
- **If it stops or hangs,** the players' games take over within about 15 seconds, and it is started again by itself.
- **It never takes what a player dropped.** Things you drop are only picked up when a player presses the key.

### How to set it up
It needs a Windows 10 or 11 PC with the game, UE4SS, this mod, and about 12 GB of free memory. **A graphics card is not needed.** It also needs Steam, signed in with an account of its own that owns the game, because an account can only run one game at a time. It can be the server PC or another one.

1. Update the server and start it once. It writes `SERVER_GAME_LINK.txt` in its folder.
2. On the PC for the hidden game, double-click `RUN-SERVER-GAME.bat` in the mod's folder, `LayOfTheLand\Binaries\Win64\ue4ss\Mods\LOTLMultiplayer`, and paste the link from that file.
3. Leave the window open. Press S in it to stop the hidden game.

The server must already have a world, because the hidden game gets it from there. Keep the link private: whoever has it can act as the server's game.

### What each player's own game still does
- Your own movement, hunger, falling and drowning, and what is in your bag.
- How hard your weapon hits. The hit is then taken off the animal's health on the server.
- Bosses and their helpers, tamed pets, a horse you ride, boomerangs and shurikens.
- Harm from burning oil, gas and acid, which already came from the shared world.

### Also changed
- A felled tree or loose piece that changes hands while it falls keeps its speed.
- Attacks of animals that another game runs can't hurt you twice.

### Good to know
- With a graphics card, the start file uses it if it has 2 GB or more. `mode=nographics` in `SERVER-GAME.txt` switches that off, `mode=graphics` always uses it.
- The server's log says when its game comes and goes. The hidden game's own `multiplayer_log.txt` says whom it looks after, who was hit, and every five minutes how it is doing.
- Make a copy of the server's `world` and `inventories` folders before you update. The saved world itself has not changed, so you can go back to 0.11.0.
- Playing together was tested in a stand-in for the game, with up to six players, older versions, a wrong link, two hidden games at once, one that hangs, a server that restarts, and bad data.
- Not solved yet, also in 0.11.0: in long tests with hundreds of random changes, one piece of furniture sometimes had a few blocks more in one game than in another.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.12.0.zip](builds/0.12.0/LOTLServer-0.12.0.zip) | `2690cf56aee2d3f71fb13d6ab3377af804a3734485a558037af0133f609a7c87` |
| [LOTLMultiplayer-0.12.0.zip](mod/0.12.0/LOTLMultiplayer-0.12.0.zip) | `89df9e54d5c0f7bfb0d987372a24fa1fbc25815d7cf93e722a7d71e19bdebd53` |
| [LOTL-Update-0.12.0.zip](mod/0.12.0/LOTL-Update-0.12.0.zip), the updater with this mod in it | `68148b765b2c98190ea671fd35aad55694ba9f0f52e0ae94e5ebf3742d50126b` |

## Server 0.11.0 and mod 0.11.0 (29 December 2026)

Test build. **Bombs, molotovs and gas bombs now go through the server**, so everyone sees them fly and go off. This has not been tried in the real game yet.

**Works with:** UE4SS v4.0.0. Sharing thrown things needs server 0.11.0, and every player needs mod 0.11.0. Older mods can still join the new server, and the new mod still works with older servers. Both go on as before, without shared bombs.

### New
- **The server keeps track of everything that is thrown:** who threw it, where it flies and where it lands. It lets each one go off once, at the same place for everyone.
- **Seen by everyone near:** bombs, molotovs, poison gas bombs, deathcap gas bombs and spider webs. The others see them fly, and see and hear them go off.
- **A bomb hurts every player near it,** not only the one who threw it. The damage is the game's own: 75 right next to it, down to 10 at about 6 metres. It also throws you back. A wall or a hill in between protects you.
- **Molotovs, gas bombs and webs burst on a player they hit.** Before, they flew right through the others. A molotov sets that player on fire.
- **Thrown by monsters:** bombs of skeletons and webs of spiders are shared the same way.
- **If the thrower leaves** while something is in the air, it goes on in the game of the player who is closest.
- Boomerangs and shurikens are seen flying too, but they don't hurt other players.
- It also works when a player hosts instead of a server.
- **`share_throws=yes`** in the mod's `settings.txt`. Change it to `no` to switch this off for yourself.
- The server's log says who threw what, how many others saw it, and on whom it burst.

### Good to know
- The flight itself is worked out by the thrower's game, because the server has no furniture, animals or physics to let something bounce off.
- Craters, burning oil, gas clouds and webs were already part of the shared world. That was checked again with the game's own functions: they are the same for everyone, and gas and old webs also disappear for everyone.
- Arrows and spells are still not seen by the others, and only do harm in the game of the player who used them.
- `multiplayer_log.txt` says for each thrown thing where it went off, and how much a bomb hurt you.
- Make a copy of the server's `world` and `inventories` folders before you update. The saved world itself has not changed, so you can go back to 0.9.0.
- Playing together was tested in a stand-in for the game, with up to four players, older versions and bad data.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.11.0.zip](builds/0.11.0/LOTLServer-0.11.0.zip) | `81636d9d04efb8673e3b8e34d76d7414f08a100b7fbf042539862d40707c4dd0` |
| [LOTLMultiplayer-0.11.0.zip](mod/0.11.0/LOTLMultiplayer-0.11.0.zip) | `1559eab1053d66fbc81a606320c5a4058bba7d6f9aaf4383b1a2f7e7439b9d7b` |
| [LOTL-Update-0.11.0.zip](mod/0.11.0/LOTL-Update-0.11.0.zip), the updater with this mod in it | `7ab0d9d1610607e52c91258266621ffafec921c80701d00b2b0f8e1068f92d5a` |

## Mod 0.10.0 (29 December 2026)

> **Correction (31 December 2026):** the bits of furniture, and barrels that hurt everyone near, did not work in the real game until mod 0.12.2. See there.

Test build. **Explosions now hurt everyone near, and everyone sees what breaks off furniture.** This has not been tried in the real game yet.

**Works with:** server 0.9.0 (nothing to change there) and UE4SS v4.0.0. Every player needs mod 0.10.0. Players who still have mod 0.9.0 can join, but don't get either of these two changes.

### New
- **A gunpowder barrel hurts every player near it**, no matter who blew it up. The damage is the game's own: 250 within about 2.5 metres, down to 10 at about 7.5 metres. It also throws you back.
- A wall or a hill between you and the barrel protects you.
- **Large bits that break off furniture are there for everyone.** When a table breaks in two, all players see both halves, in the same place. They can be pushed, carried and broken further, and they are gone for everyone when somebody picks them up.
- The server keeps the bits, so players who join later see them too.
- **Smaller bits fly off for everyone** when something is hit or destroyed.

### Fixed
- In 0.9.0, furniture that broke into several pieces disappeared completely for the other players.

### Good to know
- Large means 16 blocks or more. That is where the game itself draws the line between a piece that stays and one that only flies off.
- Bombs, exploding arrows and exploding spells still only hurt the player who used them. Thrown things are not shared yet.
- `multiplayer_log.txt` says how much damage an explosion in another player's game did to you, or that something was in between.
- `share_props=no` in `settings.txt` switches all of this off for yourself, together with shared furniture.
- Finding, building and cutting the bits was tested with the functions of the real game file. Playing together was tested in a stand-in for the game, with several players, old versions and bad data.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.10.0.zip](mod/0.10.0/LOTLMultiplayer-0.10.0.zip) | `feebee15ff4287f199c1c687ab0611f84b7578fc65ab4dd0eec27455c0078088` |
| [LOTL-Update-0.10.0.zip](mod/0.10.0/LOTL-Update-0.10.0.zip), the updater with this mod in it | `0d35a23bdd818d97e34f3b35e052af3cae5a36ce8fb3c81a514b7f3f66116ddf` |

## Server 0.9.0 and mod 0.9.0 (28 December 2026)

> **Correction (31 December 2026):** sharing furniture and barrels did not work in the real game until mod 0.12.2. See there.

Test build. **Furniture, crates, pots and barrels are now shared**, like signs and chests already were. This has not been tried in the real game yet.

**Works with:** UE4SS v4.0.0. Sharing furniture and barrels needs server 0.9.0, and every player needs mod 0.9.0. Older mods can still join the new server, and the new mod still works with older servers. Both go on as before, without shared furniture.

### New
- **Everything a player places is now on the server's list:** tables, chairs, sofas, shelves, cabinets, crates, pots, tents, ladders, all barrels and the other things you can push or cut to pieces. Signs, chests, doors and lights already were.
- **Placed or taken:** it appears or disappears for everyone.
- **Pushed, carried or thrown:** the others see it move, and it ends up in the same place for everyone.
- **Damaged:** everyone sees the same holes. If two players damage the same thing, the damage adds up.
- **Gunpowder barrels:** when one blows up, everyone sees and hears it. The crater and the damage to things around it are the same for everyone.
- **Kept by the server:** all of this is saved with the world, and players who join later get it too.
- It also works when a player hosts instead of a server.
- **`share_props=yes`** in the mod's `settings.txt`. Change it to `no` to switch this off for yourself.

### Fixed
- An animal or a felled tree could stay on the server's list after it was gone, if the game reused its memory within a second.

### Good to know
- The first player who comes to an area with the new mod tells the server what stands there. Furniture that another player has there as well is added.
- An explosion only hurts the player in whose game the barrel blew up, not the others standing next to it.
- Bits that break off furniture are only there for the player who broke it.
- Joining a server or host older than 0.9 shows a notice that furniture and barrels are not shared.
- Make a copy of the server's `world` and `inventories` folders before you update. If you go back to an older server later, it forgets the furniture and barrels. Chests and dropped things stay.
- Building, reading and cutting blocks was tested with the functions of the real game file. Playing together was tested in a stand-in for the game, with several players, old versions and bad data.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.9.0.zip](builds/0.9.0/LOTLServer-0.9.0.zip) | `769dbf8481c5a09c3b9f45f740e152398298cf2f6c451d8b40f75e6d1fa8bb1c` |
| [LOTLMultiplayer-0.9.0.zip](mod/0.9.0/LOTLMultiplayer-0.9.0.zip) | `07526c9e2502e8323b6a87871cab126ca9c05ba28399574e1c30047a65278985` |
| [LOTL-Update-0.9.0.zip](mod/0.9.0/LOTL-Update-0.9.0.zip), the updater with this mod in it | `30ac9ec2414af446fd130bba95b47176a9c6cf1ce4717882ffd7a19d32fffe3e` |

## Server 0.8.0 and mod 0.8.0 (28 December 2026)

Test build. **Players can now write to each other with a text chat.** The chat has not been tried in the real game yet.

**Works with:** UE4SS v4.0.0. The chat needs server 0.8.0 and mod 0.8.0. Older mods can still join the new server: they show chat messages as notices, but can't write. The new mod still works with older servers, without the chat.

### New
- **Text chat.** Press T, type, press Enter to send. Escape closes the line without sending. Messages show at the bottom left for 12 seconds, and T shows the last eight again.
- While you type, the keys and the mouse do nothing in the game, so your character stands still.
- It also works when a player hosts instead of a server.
- **The server window shows the chat.** `say <text>` answers, and the players see it in their chat. AMP reads the player's name and message from that line.
- **`chat_key=T`** in the mod's `settings.txt` is the key that opens the chat. `chat_key=no` switches it off.

### Fixed
- Text from other players, names included, is now always cut between two letters. A long name with accents or symbols could be cut in the middle of a letter, which the game can't read.

### Good to know
- T does nothing while another window of the game is open, or while you aim or sleep.
- Everyone on the server can read everything, and the server keeps the messages in `server_log.txt`.
- A message has up to 200 letters. A player can send five at once, then about one a second.
- If the chat window can't be made in your game, messages show as notices instead and `multiplayer_log.txt` says why.
- All tests pass in a stand-in for the game, with several players, old versions and broken text.
- Shared trees, animals and monsters from 0.7.0 are unchanged, and have not been tried by two players yet.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.8.0.zip](builds/0.8.0/LOTLServer-0.8.0.zip) | `ad27e984c5005dd41e1265f179001555ef5d5dfc4dabb5246dedc18b83728ada` |
| [LOTLMultiplayer-0.8.0.zip](mod/0.8.0/LOTLMultiplayer-0.8.0.zip) | `616a778e919e876e74d2abd24a159f547db260a9a46cbf7493642dde65da1620` |
| [LOTL-Update-0.8.0.zip](mod/0.8.0/LOTL-Update-0.8.0.zip), the updater with this mod in it | `d017f11c32272e11d23bd218c1d072e15c46c23e4b19abf009874694d806d75c` |

## Server 0.7.0 and mod 0.7.0 (28 December 2026)

Test build. **Felled trees, animals and monsters are now shared between players**, with the server in charge. None of this has been tried in the real game yet, so back up your saves first.

**Works with:** UE4SS v4.0.0. The new parts need server 0.7.0 and mod 0.7.0. Older mods can still join the new server, and the new mod still works with server 0.6.1, but then trees and animals stay each player's own, as before.

### New
- **Felled trees and other loose pieces** fall the same way for everyone and end up in the same place. An axe weakens a tree for all players, and it is gone for all when somebody breaks it up. Whoever lifts a piece takes it over.
- **Animals and monsters** are the same for everyone: which ones there are, where they walk and how much health they have. Hits from all players count, they die for everyone, and what they drop lies there once.
- **The server remembers them** in `world/movers.dat`, also after a restart. The `players` command shows how many there are.
- **`settings.txt`** in the mod's folder: `share_trees=no` or `share_mobs=no` switches one of them off for yourself, if it causes trouble.

### How it works
- Water, sand and fire run on the server itself, with a small part of the game's code. Falling trees and animals need the whole game engine, which the server does not have.
- So the server picks one player's game to run each tree and each animal, usually the closest player's. If that player leaves, it picks another. The server keeps the real state, and all other games show exactly that.

### Good to know
- The first player in an area decides which animals live there. The ones that other players had there in their own copy are removed when they join. Pets are left alone.
- A monster attacks the player whose game runs it, so normally the closest one. The others see it move, but not its attack.
- **Not shared yet:** bosses, summoned helpers, thrown weapons, arm movements, and what you dig out of a tree that already lies on the ground.
- A tree that fell before you came to an area is not there for you.
- All tests pass in a stand-in for the game, with two players, a restart of the server, old versions, and rubbish sent to the server and the players.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.7.0.zip](builds/0.7.0/LOTLServer-0.7.0.zip) | `9f93e9a53bc2abbefeecca9dcf75da3d3bca4b9978c99a7ed6b671e4faf5ffb6` |
| [LOTLMultiplayer-0.7.0.zip](mod/0.7.0/LOTLMultiplayer-0.7.0.zip) | `42e730f35ab8464971142c5b660e4d8de76f63a75cb61ca3a9e43a2654f60f7e` |
| [LOTL-Update-0.7.0.zip](mod/0.7.0/LOTL-Update-0.7.0.zip), the updater with this mod in it | `6d005a026ec0839804bba213cb3e6d390121258ac3bc7944e5051064ee30f5f1` |

## Mod 0.6.5 (28 December 2026)

Test build. A small fix for the size of held items.

**Works with:** server 0.6.1 (nothing to change there), UE4SS v4.0.0, and players who still have mod 0.6.4.

### Fixed
- **Items in other players' hands were 100 times too big.** The hands of the player model are set to 100 times life size, and an item attached to them grows with them. The game cancels that out for its own items, and now the mod does too.

### Good to know
- **Two players tried 0.6.4 in the real game:** dropped items stay and show up for the other player, and picking up, placing and crafting are shared.
- The new size works in the stand-in game, where 0.6.4 shows the same mistake. It has not been tried in the real game yet.
- You see the right size as soon as your own mod is 0.6.5. The other player does not have to update first.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.6.5.zip](mod/0.6.5/LOTLMultiplayer-0.6.5.zip) | `091fb433e960b518ad9896b1ea9a9cf44984d2fab0d86cae3b9091a42c89e07d` |
| [LOTL-Update-0.6.5.zip](mod/0.6.5/LOTL-Update-0.6.5.zip), the updater with this mod in it | `8315545524ef588296744d0ee39ebf6ee4d099416f7e824dcf5ef4843b9a5106` |

## Mod 0.6.4 (27 December 2026)

Test build. Fixes the reason that other players' items never showed up. Everyone who plays together should update.

**Works with:** server 0.6.1 (nothing to change there), UE4SS v4.0.0.

### Fixed
- **Items dropped by other players**, and **items other players hold**. Every copy the mod made arrived in the game as item number 0, and the game deletes such an item at once.
- **Your own dropped item disappearing when someone comes near.** Up to 0.6.2, the other player's game reported the item as gone after deleting its copy.
- **Chest contents** changed by other players, and **restoring your inventory** with Ctrl+F8, went the same way and are fixed too.

### Changed
- After handing over an item, the mod checks that the right one arrived. If not, it tries a second way and writes that to `multiplayer_log.txt`.
- If the test item (Ctrl+F9) disappears, a message on the screen says so.

### Good to know
- **What was wrong:** the mod hands an item to the game under the name `ItemID`. The game writes that name as `ItemId`, because another part of the engine used it first. UE4SS only finds names with exactly the same capitals and gives no error, so the item number got lost and only the amount arrived.
- **How sure this is:** a player's log from 0.6.3 shows the test item deleted within about a second, with the right amount. The stand-in game now treats names this way. In it 0.6.3 fails just like that, and 0.6.4 works. The real game confirms it: with 0.6.4 the log says `the game writes ItemID as ItemId`, and the test item shows up.
- **To check it:** load a world and press Ctrl+F9. A stick should hang in the air in front of you for 10 seconds.
- **Everyone has to update.** A player with 0.6.3 or older does not see other players' items. With 0.6.2 or older, his game also makes them disappear for everyone.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.6.4.zip](mod/0.6.4/LOTLMultiplayer-0.6.4.zip) | `6a985dd29db2bf96fd2558cf3b3ee57b6e4daf22d4f68b1c5a5b4978537391f1` |
| [LOTL-Update-0.6.4.zip](mod/0.6.4/LOTL-Update-0.6.4.zip), the updater with this mod in it | `81fa5d6645f90cee466c4aa86080e29e2948e971865d9390f6f17f3543f55ded` |

## Mod 0.6.3 (27 December 2026)

Test build. A new way of handling dropped items, because 0.6.2 didn't fix them in the real game. Everyone who plays together should update.

**Works with:** server 0.6.1 (nothing to change there), UE4SS v4.0.0.

### Changed
- **The game of the player who dropped an item decides.** It says where the item lies and when it is gone. Before, that was up to whoever stood closest, and to every game that lost the item.
- **The other players see a copy that stays where it is put.** It can't fall or roll away by itself any more, and it follows when the original moves.
- **A copy that disappears is made again.** The original is only removed when a player really picked it up or crafted with it.

### Fixed
- When a player hosts, the item list of a quick guest could count instead of the host's.

### New
- `multiplayer_log.txt` now says for every dropped item who dropped it, whether your game could show it, and what became of it.
- **Ctrl+F9** makes a test item: a stick that hangs in the air in front of you for 10 seconds. It is made like the copies of other players' items, so one player can check alone whether they show up.

### Good to know
- **What was wrong:** with 0.6.2, a copy that fell through the ground or vanished in one player's game took the original with it. In the test game that gives exactly what players saw: other players' items never show up, and your own item disappears when someone walks up to it. Why the real game loses the copies is not known yet. The new log lines are there to find out.
- If the ground under an item is dug away after the player who dropped it has left, the copy can hang in the air until the area loads again.
- **Updating:** every player runs the updater. The server stays as it is.
- Tested with simulated players, the real server 0.6.1 and a stand-in for the game that loses copies on purpose. Not tried in the real game yet.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.6.3.zip](mod/0.6.3/LOTLMultiplayer-0.6.3.zip) | `892ffd24a0403c322291267467728fe4df4d5148cf77ee959ce66b1a8456f071` |
| [LOTL-Update-0.6.3.zip](mod/0.6.3/LOTL-Update-0.6.3.zip), the updater with this mod in it | `42ef9d5c7d7006a43c5d8c1aa0bab6992589ba14a7e67286a58a7e2edcb506ab` |

## AMP template 1.0 (25 December 2026)

A template that runs the server in the AMP web panel. The server and the mod have not changed.

**Works with:** server 0.4 and newer, AMP 2.6.0.4 or newer, on Windows and on Linux (with Wine).

### New
- AMP can install, update, start and stop the server, and shows who is online. How to add it is in the [README](README.md#run-it-in-amp).
- Name, password, port, number of players, saving and water, sand and fire can be set in AMP.
- Players can be kicked from AMP's user list.
- If you want, AMP can get the game file for water, sand and fire from Steam, with a login that owns the game.
- `builds/latest/LOTLServer.zip` is always a copy of the newest server. AMP downloads that one.

### Good to know
- Installed, started and restarted in AMP 2.8 on Ubuntu, with server 0.6.1. Players joining were only simulated, with a stand-in for AMP. The Steam download and AMP on Windows are not tested.
- **For every new server build:** also copy its zip to `builds/latest/LOTLServer.zip`.

## Server 0.6.1 and mod 0.6.2 (25 December 2026)

Test build. Fixes dropped items that vanished or that the other players never saw. Update the server and every player's mod together.

**Works with:** each other, and UE4SS v4.0.0. Made for the game version built on 22 December 2026. Players with an older mod can still join, but things will go missing again.

### Fixed
- A dropped item disappeared as soon as another player came close.
- Items that other players dropped often didn't show up at all.
- Things that were taken or destroyed stayed on the server's list, all at the middle of the map.

**The cause:** for up to a minute after something is destroyed, the game answers every question about it with zeros. The mod took that for "it is still there, at position 0, 0, 0" and told everyone. The game also uses the memory of destroyed things for new ones, so a new item could be mistaken for an old one. The mod now reads the game's own mark for destroyed things and checks that a thing is still the same one.

### New
- When server 0.6.1 starts for the first time, it repairs its list: items that players dropped and that ended up in the middle of the map go back to where they were dropped. It says how many there were. Items that had really been picked up come back too, so you may find a few twice. Items that server 0.6 had already crossed off its list can't be brought back this way.
- The server no longer accepts anything at position 0, 0, 0.

### Good to know
- **Updating:** close the game and stop the server. Replace `LOTLServer.exe` and keep the `world` and `inventories` folders. Every player runs the updater.
- Tested with simulated players, a copy of a real server's list, and a stand-in for the game that now treats destroyed things the way the real game does. Not tried in the real game yet.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.6.1.zip](builds/0.6.1/LOTLServer-0.6.1.zip) | `4490c7fc17a52e49008512e7a04527faea0c972f82e0fe5e5f17a50f93ac9e0e` |
| LOTLServer.exe (inside the zip) | `64785da6bf7d931ad76de38f9e35b96f6cf0f00ea6d44f6eccceab424a944fc3` |
| [LOTLMultiplayer-0.6.2.zip](mod/0.6.2/LOTLMultiplayer-0.6.2.zip) | `e54ddfc358cb11e82ec6a5147a02c857b4c5892d319417b4f8d1f3ad7cca71ba` |
| [LOTL-Update-0.6.2.zip](mod/0.6.2/LOTL-Update-0.6.2.zip), the updater with this mod in it | `34ab6ac53eafd906d7faa92afb68e78bcb51c96e754065f2d8f5a7084c115ca6` |

The [source code](source) builds the same `LOTLServer.exe`.

## Mod 0.6.1 (25 December 2026)

Test build. Fixes saving and restoring your inventory. Everyone who plays together should update.

**Works with:** server 0.6 (nothing to change there), UE4SS v4.0.0.

### Fixed
- Restored items go back into the slots they were in. Before, they moved to the first free slots and stacks were merged, and upgrades could end up on another item. The mixed-up version was then saved on the server.
- Armour and artifacts you wear are now saved and restored too. Before, the server never got them.
- Building materials stack to 256,000, but one stack of more than 100,000 made the whole saved inventory unreadable.
- The same limit hit shared chests and dropped items: a stack of more than 100,000 made that chest slot empty for the other players, and dropped stacks of that size didn't show up for them.
- A new player who downloads the world no longer starts with the armour of the person it came from.

### Good to know
- **Updating:** if you have the same things as last time, your saved inventory is taken over by itself, and your armour is added to it. Loading a copy that 0.6.0 saved leaves the armour you wear alone.
- Don't go back to 0.6.0 afterwards: it can't restore an inventory with armour in it.
- Tested with the real server 0.6 and the mod's real network file, but with a stand-in for the game. Not tried in the real game yet.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.6.1.zip](mod/0.6.1/LOTLMultiplayer-0.6.1.zip) | `ab72539c4a4cf21e5f6cb709b1f3358836c7cf24bbc7676b16a540f9315e6296` |
| [LOTL-Update-0.6.1.zip](mod/0.6.1/LOTL-Update-0.6.1.zip), the updater with this mod in it | `3e127fa339fba38d50b3119ce629769f20334cf8a262ca054919a3439c5a1ea6` |

## Mod updater 1.0 (25 December 2026)

A file that updates the multiplayer mod. The mod and the server themselves have not changed.

**Works with:** every version of the mod, and first installations.

### New
- `UPDATE-MOD.bat` finds the game in your Steam folders, removes the old mod files, puts in the ones from the zip next to it and checks them.
- It keeps your player key, server link, saved inventories and logs, and leaves other mods alone.
- It waits until the game is closed, asks before it puts in an older version, and says so if UE4SS is missing.

### Good to know
- Tested with Wine on Linux with a made-up Steam folder, not on a real Windows PC yet.
- Windows may warn that the file is not signed.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTL-Update-0.6.0.zip](mod/0.6.0/LOTL-Update-0.6.0.zip), with mod 0.6.0 in it | `f7c9c3424ae895b2ed09662b8a52367dc3c9c099d99506f585cd3cfc58f56422` |
| [UPDATE-MOD.bat](source/updater/UPDATE-MOD.bat) (inside the zip) | `626f7f0bd71cacddfd402b8c248f6de4e00ff719a4d8039fc6fa538fd8a2c609` |

## Server 0.6 (25 December 2026)

Test build. Dropped and placed things are now shared.

**Works with:** mod 0.6.0. Players with mod 0.4 or 0.5 can still join, but dropped and placed things are not shared with them. Made for the game version built on 22 December 2026.

### New
- The server keeps a list of everything that lies around or was placed: dropped items, chests and what is in them, doors, lights, signs, portals, campfires and so on. It passes on every change and saves the list.
- Players who join later, or who were far away, get the current state of an area when they come near it.
- If two players grab the same item at the same moment, only one keeps it.
- `players` also shows how many things the server knows about.

### Good to know
- **Updating:** stop the server, replace `LOTLServer.exe` and keep your folders. Everyone needs mod 0.6.0 too.
- The server learns an area from the first player who gets there. Things that another player has there as well are added, so things you each placed before this update should show up for everyone.
- In the real game so far, a PC with mod 0.6.0 sent a placed sign and a village's furniture and chests to the server. That another player then sees them is only tested with simulated players.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLServer-0.6.zip](builds/0.6/LOTLServer-0.6.zip) | `6c19c60176ac1aae08c6421bd2a5c71266377d755311546b39dbea5ca2c1e17b` |
| LOTLServer.exe (inside the zip) | `6b4015ad8e6ff39dfc024dee6a2629847b7253bf639d10d8ce694c0d9059c7df` |

The [source code](source) builds the same `LOTLServer.exe`.

## Mod 0.6.0 (25 December 2026)

Test build.

**Works with:** server 0.6, UE4SS v4.0.0. With an older server or older players you can still play, but dropped and placed things are not shared with them.

### New
- Dropped items are shared: you see what others drop, and when someone picks something up it is gone for everyone.
- Placed things are shared, with what is in them and their state: chests, doors, lights, signs, portals, campfires, smelteries, traps and so on.
- You see what other players hold, in both hands. Torches and lanterns give light.
- This also works when a player hosts with F7. Then the host's world counts: placed things that only exist in a guest's copy of the world are removed from that copy.

### Fixed
- Other players' bodies were not animated: they slid around without moving their legs.

### Not shared yet
- Animals, monsters, combat, thrown weapons, swinging and other arm movements, and fallen trees that lie around in one piece.

### Good to know
- In the real game so far, a PC with mod 0.6.0 sent a placed sign and a village's furniture and chests to the server. That another player then sees them is only tested with simulated players. Joining and seeing each other were confirmed in the real game with mod 0.5.0.
- Don't play the shared world offline. Things you pick up or move offline are back in their place when you join again.

### Files
| File | SHA-256 |
| --- | --- |
| [LOTLMultiplayer-0.6.0.zip](mod/0.6.0/LOTLMultiplayer-0.6.0.zip) | `3626ff0916b1dd5d67a03fdbfeb018ad12b0d78cd60e4e7df9ec56285649538d` |

## Mod Kit 1.0 (24 December 2026)

First version. The Mod Kit has moved to [its own repository](https://github.com/csdave420/LOTLModKit), with its [patch notes](https://github.com/csdave420/LOTLModKit/blob/main/CHANGELOG.md) and downloads.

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
- The game crashed at the main menu with UE4SS v4.0.0. UE4SS picked the wrong function in the game to hook. The mod now comes with a small file that points it to the right one. Confirmed in the real game on 24 December 2026.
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
