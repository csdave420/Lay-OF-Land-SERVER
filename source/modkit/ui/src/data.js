// The game's items, recipes and so on, and the commands mods can use.
import { api } from "./lib.js";
export const G = { data: null, items: new Map(), from: "" };
export async function loadCatalog() {
  const r = await api("GET", "catalog"); G.data = r.data; G.from = r.from; G.items = new Map(r.data.items.map((i) => [i.id, i]));
  const twice = {}; for (const i of r.data.items) (twice[i.name] ||= []).push(i);
  for (const l of Object.values(twice)) if (l.length > 1) l.forEach((i) => (i.name = `${i.name} (${i.id})`));
}
export const itemName = (id) => G.items.get(id)?.name || (id ? "Item " + id : "Nothing");
export const TABS = [["item", "Items", "items"], ["recipe", "Recipes", "recipes"], ["creature", "Creatures", "creatures"], ["loot", "Loot", "loot"], ["spell", "Spells", "spells"], ["player", "Player", null], ["world", "World", null]];
export function rows(kind) {
  const d = G.data;
  if (kind === "player") return [{ key: "player", name: "All players", group: "", path: d.player.path, f: d.player.f }];
  if (kind === "world") return [{ key: "world", name: "Animals and monsters", group: "", path: "", f: d.world.f }];
  return d[TABS.find((t) => t[0] === kind)[2]];
}
export const nameOf = (kind, x) => kind === "recipe" ? itemName(x.f.ProducedItem) : x.name;
const need = (g) => g.items.length > 3 ? `any of ${g.items.length} items` : g.items.map(itemName).join(" or ");
export const subOf = (kind, x) => kind === "recipe" ? (x.stations?.length ? itemName(x.stations[0]) + ": " : "") + x.ing.map((g) => `${g.n} ${need(g)}`).join(", ") : kind === "loot" ? x.items.map((i) => itemName(i.item)).join(", ") : kind === "item" ? `${x.group}, ID ${x.id}` : x.group;
export function fieldsOf(kind, x) {
  const F = G.data.fields;
  if (kind === "item") { const all = Object.assign({}, ...Object.entries(F).filter(([k]) => k !== k.toUpperCase()).map(([, v]) => v)); const l = G.data.classes[x.cls] || G.data.classes.Item; const own = l.filter((k) => !(k in F.Item)); return [...own, ...l.filter((k) => k in F.Item)].map((k) => [k, all[k]]); }
  if (kind === "loot") return [];
  return Object.entries(F[kind.toUpperCase()]).filter(([, m]) => !m.only || m.only === x.cls);
}
export const show = (m, v) => v == null ? "not known" : m.kind === "item" ? itemName(v) : m.kind === "enum" ? (m.options.find((o) => o[0] === v) || [0, v])[1] : m.kind === "bool" ? (v ? "yes" : "no") : String(+Number(v).toPrecision(6));
export const CMDS = [
  ["When something happens", [
    ["lotl.onWorld(fn)", "Runs your code each time a world has loaded.", "lotl.onWorld(function(player)\n    \nend)\n"],
    ["lotl.onLeave(fn)", "Runs your code when you leave a world.", "lotl.onLeave(function()\n    \nend)\n"],
    ["lotl.key(\"F5\", fn)", "Runs your code when a key is pressed. \"CTRL+G\" and \"SHIFT+F5\" work too.", "lotl.key(\"F5\", function(player)\n    \nend)\n"],
    ["lotl.every(ms, fn)", "Runs your code again and again while you are in a world. 1000 is one second.", "lotl.every(1000, function()\n    \nend)\n"],
    ["lotl.after(ms, fn)", "Runs your code once, a bit later.", "lotl.after(3000, function()\n    \nend)\n"]]],
  ["Messages", [
    ["lotl.message(text)", "Shows a message on the screen.", "lotl.message(\"Hello\")"],
    ["lotl.log(text)", "Writes to the log. You see it below the editor.", "lotl.log(\"here\")"]]],
  ["Items", [
    ["lotl.give(item, count)", "Gives items and tells you how many fitted in.", "lotl.give(\"Rope\", 5)"],
    ["lotl.take(item, count)", "Takes items away and tells you how many.", "lotl.take(\"Rope\", 5)"],
    ["lotl.count(item)", "How many the player has.", "lotl.count(\"Rope\")"],
    ["lotl.held()", "ID of the item in the player's hand.", "lotl.held()"],
    ["lotl.item(item)", "The item's data. lotl.item(\"Rope\").MaxItemStack is its stack size.", "lotl.item(\"Rope\")"],
    ["lotl.itemName(id)", "Turns an ID into a name.", "lotl.itemName(4)"],
    ["lotl.itemId(name)", "Turns a name into an ID.", "lotl.itemId(\"Rope\")"]]],
  ["The player", [
    ["lotl.position()", "Where the player is: { X, Y, Z }. 100 is one metre.", "local at = lotl.position()"],
    ["lotl.look()", "The spot the player looks at, or nil if it is too far away.", "local at = lotl.look()\nif at then\n    \nend"],
    ["lotl.inFront(distance)", "The spot this far in front of the player.", "local at = lotl.inFront(300)"],
    ["lotl.teleport(position)", "Moves the player.", "lotl.teleport({ X = 0, Y = 0, Z = 5000 })"],
    ["lotl.heal(amount)", "Adds health, all of it without an amount.", "lotl.heal()"],
    ["lotl.player()", "The player itself, with all its values. See Game data, PlayerCharacter.", "local player = lotl.player()"],
    ["lotl.players()", "All players in split screen.", "for _, player in ipairs(lotl.players()) do\n    \nend"]]],
  ["The world", [
    ["lotl.time()", "Time of day. 0 is midnight, 1200 is noon, 2400 is midnight again.", "lotl.time()"],
    ["lotl.setTime(time)", "Changes the time of day.", "lotl.setTime(1200)"],
    ["lotl.stopTime(true)", "Stops the clock. With false it goes on.", "lotl.stopTime(true)"],
    ["lotl.spawn(creature, position)", "Makes a creature appear. Without a position, in front of the player.", "lotl.spawn(\"Deer\")"],
    ["lotl.dig(position, radius)", "Digs a round hole. 100 is one metre, 400 is the most.", "lotl.dig(at, 100)"],
    ["lotl.pour(what, position, size)", "\"acid\", \"oil\", \"gas\", \"snow\" or \"fire\". Size 1 to 10.", "lotl.pour(\"snow\", at, 5)"],
    ["lotl.voxelAt(position)", "The number of the voxel there.", "lotl.voxelAt(at)"],
    ["lotl.voxelName(number)", "Turns a voxel number into a name.", "lotl.voxelName(lotl.voxelAt(at))"],
    ["lotl.worldName()", "The name of the world.", "lotl.worldName()"]]],
  ["For experts", [
    ["lotl.game()", "The game itself (MainGameMode).", "lotl.game()"],
    ["lotl.items()", "The ItemManager.", "lotl.items()"],
    ["lotl.world()", "The ground (MainVoxelWorld).", "lotl.world()"],
    ["lotl.find(name)", "Any object by its full name, or nil.", "lotl.find(\"/Script/Voxel.Default__VoxelTools\")"],
    ["lotl.valid(object)", "Whether an object still exists.", "lotl.valid(object)"],
    ["lotl.folder", "The folder of your mod, to keep files in.", "lotl.folder"]]]];
