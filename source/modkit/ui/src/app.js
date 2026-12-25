import { h, fill, api, toast, act, dialog, num, hit, cap } from "./lib.js";
import { G, loadCatalog, itemName, TABS, rows, nameOf, subOf, fieldsOf, show, CMDS } from "./data.js";
import { editor, syntaxError } from "./code.js";

let S = null;                                                               // what the Mod Kit knows right now
const main = document.getElementById("main"); const nav = document.querySelector("nav");
let page = null;                                                            // { update(), leave() } of the page on screen
const LOG = []; const logSubs = new Set();
const linked = () => S?.link?.on === true;
const mod = (id) => (S.mods || []).find((m) => m.id === id);
const go = (to) => { location.hash = to; };
const ready = () => S.game.found && S.loader?.installed && !S.loader.off && S.fix?.installed && S.helper?.installed && S.helper.current;

/* ---------------------------------------------------------------- the ground */
const LAYERS = [["mods", "My mods", "Make, change and share"], ["data", "Game data", "Items, creatures, code names"], ["live", "Live game", "Try things while you play"], ["log", "Log", "What the mods report"], ["setup", "Set up", "Mod loader and helper"]];
function drawNav() {
  const cur = location.hash.slice(1).split("/")[0] || "mods"; const st = !S.game.found ? "Game not found yet" : linked() ? (S.link.world ? "Connected. World: " + S.link.world : "Connected to the game") : S.running ? "The game is running, but the helper doesn't answer" : "The game is not running";
  const todo = ready() ? 0 : 1;
  fill(nav, h("div.sky", null, h("b", null, "LOTL Mod Kit"), h("div.where", { role: "status" }, h("span.sun", { class: linked() ? "on" : "" }), h("span", null, st))),
    LAYERS.map(([id, name, sub]) => h("button.layer", { "aria-current": cur === id || (cur === "mod" && id === "mods") ? "page" : null, onclick: () => go(id) }, h("span", null, name, id === "setup" && todo ? h("span.badge", { title: "Something is left to do" }, "!") : ""), h("small", null, sub))));
}

/* ---------------------------------------------------------------- choosing an item */
function pickItem(title, start) {
  let res; const found = h("div.list", { style: "height:340px;flex:none" }); const q = h("input", { type: "search", placeholder: "Search by name or ID", autofocus: true, "aria-label": "Search items", oninput: () => draw() });
  const draw = () => { const l = G.data.items.filter((i) => hit(q.value, i.name, i.group, "" + i.id)).slice(0, 200); fill(found, l.length ? l.map((i) => h("button", { type: "button", "aria-selected": i.id === start ? "true" : null, onclick: () => res(i.id) }, i.name, h("small", null, `${i.group}, ID ${i.id}`))) : h("div.empty", null, "No item has that name.")); };
  draw();
  return new Promise((r) => {
    const d = h("dialog", { "aria-label": title }); res = (v) => { d.close(); d.remove(); r(v); };
    d.addEventListener("cancel", (e) => { e.preventDefault(); res(null); }); d.addEventListener("mousedown", (e) => { if (e.target === d) res(null); });
    q.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); found.querySelector("button")?.click(); } });
    fill(d, h("div.stack", null, h("h2", null, title), q, found, h("div.row.end", null, h("button.b", { onclick: () => res(null) }, "Cancel")))); document.body.append(d); d.showModal(); q.focus();
  });
}

/* ---------------------------------------------------------------- my mods */
const KINDS = [["tweaks", "Change values", "Damage, stack sizes, recipes, creatures, loot. No code needed."], ["blank", "Empty script", "A few lines to start from."], ["give", "Items on a key", "Press a key to get the items you list."], ["starter", "Starter kit", "Items for everyone who enters a world for the first time."], ["ground", "Dig and snow", "Dig big holes with a key, pour snow with SHIFT."], ["creature", "Creature on a key", "Makes a deer, a bear or a boss appear."], ["time", "Day and night", "Switch between day and night, or stop the clock."]];
const KEYS = ["F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F11", "F12", "G", "H", "J", "K", "L", "N", "O", "P", "U", "Y", "NUM_ONE", "NUM_TWO", "NUM_THREE", "NUM_FOUR", "NUM_FIVE", "INS", "HOME", "END", "PAGE_UP", "PAGE_DOWN"];
const DIGIT = ["ZERO", "ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE"];
const keyName = (k) => k.replace(/^NUM_(.+)/, (_, n) => "Numpad " + (DIGIT.includes(n) ? DIGIT.indexOf(n) : n.toLowerCase())).replace("PAGE_UP", "Page up").replace("PAGE_DOWN", "Page down").replace("INS", "Insert").replace("HOME", "Home").replace("END", "End");
async function newMod() {
  if (!S.loader?.installed) { toast("Install the mod loader first, on the page \"Set up\"", true); return; }
  const used = {}; for (const m of S.mods) for (const k of m.keys) if (m.on) (used[k] ||= []).push(m.name);
  const free = KEYS.find((k) => k !== "F1" && k !== "F12" && !used[k]) || "F5";
  const name = h("input", { autofocus: true, maxlength: 60, placeholder: "Better swords" }); const author = h("input", { maxlength: 60, value: S.author || "" });
  const key = h("select", null, KEYS.map((k) => h("option", { value: k, selected: k === free }, keyName(k) + (used[k] ? ` (used by ${used[k][0]})` : "")))); const keyRow = h("label.f", { hidden: true }, "Key", key);
  const kinds = h("div.kinds", { role: "radiogroup", "aria-label": "What should it do?", onchange: (e) => (keyRow.hidden = ["tweaks", "starter"].includes(e.target.value)) }, KINDS.map(([v, a, b], i) => h("label", null, h("input", { type: "radio", name: "kind", value: v, checked: i === 0 }), h("b", null, a), h("small", null, b))));
  const id = await dialog("New mod", [h("div.row", null, h("label.f", { style: "flex:2 1 260px" }, "Name", name), h("label.f", { style: "flex:1 1 160px" }, "Made by", author)), kinds, keyRow], [["Cancel", null], ["Create mod", async () => {
    try { return (await api("POST", "mods", { name: name.value, author: author.value, template: kinds.querySelector(":checked").value, key: key.value })).id; } catch (e) { toast(e.message, true); name.focus(); }
  }, "main"]]);
  if (id) go("mod/" + id);
}
async function openZip(file) {
  if (!file) return; toast("Reading " + file.name);
  const r = await act(() => api("POST", "zip?name=" + encodeURIComponent(file.name), undefined, file)); if (!r) return;
  const p = r.plan; const again = p.mods.filter((m) => m.exists); const prog = p.mods.filter((m) => m.program);
  const ok = await dialog(p.loader ? "Install the mod loader?" : "Install this?", h("div.stack", null,
    p.loader ? h("p", null, "This zip holds UE4SS, the mod loader. Your own settings and mod list stay as they are.") : null,
    p.mods.length ? h("p", null, "Mods: ", h("b", null, p.mods.map((m) => m.id).join(", "))) : null, p.paks.length ? h("p", null, "Asset files: ", h("b", null, p.paks.join(", "))) : null,
    again.length ? h("p", null, `You already have ${again.map((m) => m.id).join(", ")}. The old version is moved to the folder ue4ss\\ModKitBackups, with the settings and files it saved.`) : null,
    prog.length || p.loader ? h("div.note.warn", null, h("p", null, `${p.loader ? "It" : prog.map((m) => m.id).join(", ")} contains program files, which can do anything on your PC. Only go on if you trust where the zip came from.`)) : null,
    p.skipped ? h("p.soft.small", null, `${p.skipped} other files in the zip are left out.`) : null), [["Cancel", false], ["Install", true, "main"]]);
  if (ok) await act(() => api("POST", "zip/" + r.id), S.running ? "Installed. Restart the game to load it" : "Installed");
}
const zipInput = h("input", { type: "file", accept: ".zip", hidden: true, onchange: () => { openZip(zipInput.files[0]); zipInput.value = ""; } }); document.body.append(zipInput);
async function removeMod(m) {
  const ok = await dialog(`Remove ${m.name}?`, h("p", null, "The mod folder is moved to ue4ss\\ModKitBackups inside the game's folder, so you can get it back."), [["Keep it", false], ["Remove", true, "danger"]]);
  if (ok && await act(() => api("POST", `mods/${m.id}/remove`), m.name + " removed")) if (location.hash.includes(m.id)) go("mods");
}
function modStatus(m) {
  const r = [];
  if (m.problem) r.push(h("span.badt", null, m.problem));
  if (m.kind === "tweaks") r.push(h("span", null, m.changes === 1 ? "1 thing changed" : `${m.changes} things changed`)); else if (m.keys.length) r.push(h("span", null, "Keys: " + m.keys.map((k) => k.split("+").map(keyName).join("+")).join(", ")));
  if (m.restart) r.push(h("span.warnt", null, "Restart the game to load it"));
  if (m.applied?.problems?.length) r.push(h("span.badt", null, "Problem: " + m.applied.problems[0])); else if (m.applied && m.on && !m.applied.note && linked()) r.push(h("span.good", null, "Active in the game"));
  return r.flatMap((x, i) => (i ? [". ", x] : [x]));
}
function modRow(m) {
  return h("div.mod", null, h("button.sw", { role: "switch", "aria-checked": String(m.on), "aria-label": m.name, title: m.on ? "Turn off" : "Turn on", onclick: () => act(() => api("POST", `mods/${m.id}/on`, { on: !m.on }), S.running && !(m.kind === "tweaks" && !m.restart) ? `${m.name} is ${m.on ? "off" : "on"} after the game restarts` : `${m.name} is ${m.on ? "off" : "on"}`) }),
    h("div", { class: m.on ? "" : "off" }, h("h3", null, m.name, m.version || m.author ? h("span.soft", null, `  ${m.version || ""}${m.author ? " by " + m.author : ""}`) : ""), h("div.soft.small", null, modStatus(m))),
    h("div.row", null, m.old ? h("button.b", { title: "Gives this mod the newest lotl.lua", onclick: () => act(() => api("POST", `mods/${m.id}/helper`), "Updated") }, "Update commands") : null,
      m.ours ? h("button.b", { onclick: () => go("mod/" + m.id) }, m.kind === "tweaks" ? "Change values" : "Edit script") : null, m.ours ? h("a.b", { href: `/api/mods/${m.id}/zip`, download: "" }, "Share") : null,
      h("button.b.quiet", { onclick: () => act(() => api("POST", `mods/${m.id}/folder`)) }, "Open folder"), m.builtin ? null : h("button.b.quiet.danger", { onclick: () => removeMod(m) }, "Remove")));
}
function modsPage() {
  const el = h("div.page"); let last = "";
  const update = () => {
    const k = JSON.stringify([S.mods, S.paks, S.running, S.loader, S.fix, S.helper, linked()]); if (k === last) return; last = k; const ms = S.mods || []; const ours = ms.filter((m) => m.ours); const other = ms.filter((m) => !m.ours && !m.builtin); const base = ms.filter((m) => m.builtin); const open = el.querySelector("details")?.open;
    fill(el, h("div.head", null, h("h1", null, "My mods"), h("button.b", { onclick: () => zipInput.click() }, "Install a zip"), h("button.b.main", { onclick: newMod }, "New mod")),
      S.loader?.off ? h("div.note.warn", null, h("p", null, "All mods are off. The game starts as if you had none."), h("button.b", { onclick: () => act(() => api("POST", "setup/off", { off: false }), "Mods are on again") }, "Turn mods on")) : !ready() ? h("div.note.warn", null, h("p", null, "Setting up isn't finished, so mods may not work yet."), h("button.b", { onclick: () => go("setup") }, "Go to Set up")) : null,
      ours.length ? h("div.mods", null, ours.map(modRow)) : h("div.note", null, h("p", null, "You haven't made a mod yet. The easiest start is \"Change values\": pick a sword, type a new damage number, and play."), h("button.b.main", { onclick: newMod }, "Make your first mod")),
      other.length ? h("div.stack", null, h("h2", null, "Other mods"), h("div.mods", null, other.map(modRow))) : null,
      S.paks?.length ? h("div.stack", null, h("h2", null, "Asset mods"), h("p.soft", null, "Files that replace or add pictures, sounds and models. They load when the game starts."), h("div.mods", null, S.paks.map((p) => h("div.mod", null, h("button.sw", { role: "switch", "aria-checked": String(p.on), "aria-label": p.name, onclick: () => act(() => api("POST", "paks/on", { id: p.id, on: !p.on }), S.running ? "Changes when the game restarts" : null) }), h("h3", null, p.name), h("span.soft", null, p.folder))))) : null,
      base.length ? h("details", { open }, h("summary", null, "Parts of the mod loader"), h("p.soft", { style: "margin:8px 0" }, "UE4SS brings these along. Leave them as they are unless you know why."), h("div.mods", null, base.map(modRow))) : null);
  };
  update(); return { el, update };
}

/* ---------------------------------------------------------------- one mod */
async function modPage(id) {
  const r = await api("GET", "mods/" + id); if (!r.info) throw new Error("This mod was not made with the Mod Kit, so it can't be edited here."); return r.info.kind === "tweaks" ? tweakPage(id, r.info) : scriptPage(id, r);
}
async function editInfo(id, info) {
  const f = { name: h("input", { value: info.name, maxlength: 60 }), author: h("input", { value: info.author, maxlength: 60 }), version: h("input", { value: info.version, maxlength: 20 }), about: h("textarea", { rows: 4, value: info.about }) };
  const ok = await dialog("About this mod", [h("label.f", null, "Name", f.name), h("div.row", null, h("label.f", { style: "flex:1" }, "Made by", f.author), h("label.f", { style: "flex:1" }, "Version", f.version)), h("label.f", null, "What it does", h("span", null, "Goes into the README of the zip you share."), f.about)], [["Cancel", false], ["Save", true, "main"]]);
  if (!ok) return false; const q = Object.fromEntries(Object.entries(f).map(([k, e]) => [k, e.value.trim()])); if (!(await act(() => api("PUT", `mods/${id}/info`, q), "Saved"))) return false; Object.assign(info, q, { name: q.name || info.name }); return true;
}
function modHead(id, info, status, extra) {
  const title = h("h1", null, info.name);
  return h("div.head", null, h("button.b.quiet", { onclick: () => go("mods"), "aria-label": "Back to my mods" }, "Back"), h("div.title", null, title, status), extra, h("button.b", { onclick: async () => { if (await editInfo(id, info)) title.textContent = info.name; } }, "Name and version"), h("a.b", { href: `/api/mods/${id}/zip`, download: "" }, "Share"));
}

function tweakPage(id, info) {
  const changes = new Map((info.changes || []).map((c) => [c.kind + ":" + c.key, c])); const old = [...changes.keys()].filter((k) => { const [kind, key] = [k.slice(0, k.indexOf(":")), k.slice(k.indexOf(":") + 1)]; return !rows(kind).some((x) => x.key === key); });
  let kind = "item", sel = null, timer, dirty = false, saving = Promise.resolve();
  const status = h("span.small", { role: "status" }); const list = h("div.list", { role: "listbox", "aria-label": "Choose what to change" }); const sheet = h("div.sheet"); const tabs = h("div.tabs", { role: "tablist" });
  const q = h("input", { type: "search", placeholder: "Search", "aria-label": "Search", oninput: () => drawList() }); const grp = h("select", { "aria-label": "Group", onchange: () => drawList() }); const only = h("input", { type: "checkbox", onchange: () => drawList() });
  const many = h("button.b", { onclick: () => changeMany() }, "Change many");
  const ch = (x, make) => { const k = kind + ":" + x.key; let c = changes.get(k); if (!c && make) { c = { kind, key: x.key, path: x.path, label: kind === "recipe" ? "Recipe for " + nameOf(kind, x) : x.name }; changes.set(k, c); } return c; };
  const tidy = (x) => { const k = kind + ":" + x.key; const c = changes.get(k); if (c && !Object.keys(c.set || {}).length && !c.ingredients && !Object.keys(c.drops || {}).length) changes.delete(k); };
  const drawStatus = () => {
    const m = mod(id); const a = m?.applied; let t = "Saved", c = "soft";
    if (dirty) t = "Saving"; else if (m && !m.on) t = "Saved. This mod is off"; else if (m?.restart) (t = "Saved. Restart the game to load this mod"), (c = "warnt"); else if (a?.problems?.length) (t = "Problem in the game: " + a.problems.join("; ")), (c = "badt"); else if (a && linked()) (t = a.note ? "Saved. Starts working when you open a world" : `Active in the game: ${a.n} of ${changes.size}`), (c = a.note ? "soft" : "good");
    status.className = "small " + c; status.textContent = t;
  };
  const save = () => { dirty = true; drawStatus(); clearTimeout(timer); timer = setTimeout(flush, 450); };
  const flush = () => { clearTimeout(timer); if (!dirty) return saving; return (saving = saving.then(async () => { try { await api("PUT", `mods/${id}/changes`, [...changes.values()]); dirty = false; drawStatus(); } catch (e) { status.className = "small badt"; status.textContent = "Not saved: " + e.message; } })); };
  const shown = () => rows(kind).filter((x) => (!only.checked || changes.has(kind + ":" + x.key)) && (!grp.value || x.group === grp.value) && hit(q.value, nameOf(kind, x), subOf(kind, x), x.key, x.id == null ? "" : "" + x.id));
  function drawTabs() {
    fill(tabs, TABS.map(([k, label]) => { const n = [...changes.values()].filter((c) => c.kind === k).length; return h("button", { role: "tab", "aria-selected": String(k === kind), onclick: () => { kind = k; sel = null; q.value = ""; only.checked = false; start(); } }, label, n ? h("i", null, n) : ""); }));
  }
  function start() {
    const gs = [...new Set(rows(kind).map((x) => x.group).filter(Boolean))].sort(); fill(grp, h("option", { value: "" }, "All groups"), gs.map((g) => h("option", { value: g }, g))); const single = rows(kind).length === 1;
    for (const e of [q.parentElement, grp.parentElement]) if (e) e.hidden = single; many.hidden = kind === "loot" || single; if (single) sel = rows(kind)[0]; drawTabs(); drawList(); drawSheet();
  }
  function drawList() {
    const l = shown(); const top = list.scrollTop;
    fill(list, l.length ? l.slice(0, 500).map((x) => h("button", { role: "option", class: changes.has(kind + ":" + x.key) ? "ch" : "", "aria-selected": String(sel === x), onclick: () => { sel = x; drawList(); drawSheet(); } }, nameOf(kind, x), h("small", null, subOf(kind, x)))) : h("div.empty", null, only.checked ? "Nothing changed here yet." : "Nothing fits your search.")); list.scrollTop = top;
  }
  function touched(x) { tidy(x); drawTabs(); drawList(); save(); }
  function field(x, k, m) {
    const base = x.f[k]; const cur = () => { const s = ch(x)?.set; return s && k in s ? s[k] : base; }; const row = h("div.val"); const err = h("div.err", { hidden: true });
    const set = (v) => { err.hidden = true; const c = ch(x, true); c.set ||= {}; if (v === base) delete c.set[k]; else c.set[k] = v; if (!Object.keys(c.set).length) delete c.set; touched(x); mark(); };
    let input;
    if (m.kind === "bool") input = h("label.c", null, h("input", { type: "checkbox", checked: !!cur(), onchange: (e) => set(e.target.checked) }), h("span", null, "Yes"));
    else if (m.kind === "enum") input = h("select", { onchange: (e) => set(+e.target.value) }, m.options.map(([v, t]) => h("option", { value: v, selected: v === cur() }, t)));
    else if (m.kind === "item") input = h("button.pick", { onclick: async () => { const v = await pickItem(m.label, cur()); if (v != null) { set(v); input.textContent = itemName(v); } } }, itemName(cur()));
    else input = h("input", { inputmode: "decimal", value: cur() == null ? "" : show(m, cur()), "aria-label": m.label, oninput: (e) => {
      const t = e.target.value.trim().replace(",", "."); const v = Number(t); const bad = t === "" || !Number.isFinite(v) ? "Type a number." : m.kind === "int" && !Number.isInteger(v) ? "Only whole numbers work here." : v < m.min || v > m.max ? `It can go from ${m.min} to ${m.max}.` : "";
      e.target.classList.toggle("bad", !!bad); err.hidden = !bad; err.textContent = bad; if (!bad) set(Math.abs(v - base) < 1e-9 ? base : v);
    } });
    const was = h("div.was");
    function mark() { const c = cur() !== base; row.classList.toggle("ch", c); fill(was, "Game: " + show(m, base), c ? h("button.b.quiet", { onclick: () => { set(base); const n = field(x, k, m); row.replaceWith(n); } }, "Put back") : ""); }
    fill(row, h("b", null, m.label, m.help ? h("small", null, m.help) : ""), input, was, err); mark(); return row;
  }
  function ingredients(x) {
    const box = h("div"); const base = x.ing.map((g) => ({ items: [...g.items].sort((a, b) => a - b), n: g.n, use: g.use })); const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
    const cur = () => (ch(x)?.ingredients || base).map((g) => ({ ...g, items: [...g.items] })); const set = (l) => { const c = ch(x, true); if (same(l, base)) delete c.ingredients; else c.ingredients = l; touched(x); };
    const draw = () => {
      const l = cur(); const changed = !!ch(x)?.ingredients;
      fill(box, h("div.row", null, h("h3", null, "Needs"), changed ? h("button.b.quiet", { onclick: () => { set(base); draw(); } }, "Put all back") : ""), l.map((g, i) => h("div.ing", null,
        h("input", { inputmode: "numeric", value: g.n, "aria-label": "Amount", oninput: (e) => { const v = Number(e.target.value); const bad = !Number.isInteger(v) || v < 1 || v > 10000000; e.target.classList.toggle("bad", bad); if (!bad) { const n = cur(); n[i].n = v; set(n); } } }),
        h("div.chips", null, g.items.slice(0, 12).flatMap((it, k) => [k ? h("span.soft", null, "or") : "", h("span.chip", null, itemName(it), g.items.length > 1 ? h("button", { "aria-label": "Take out " + itemName(it), onclick: () => { const n = cur(); n[i].items.splice(k, 1); set(n); draw(); } }, "×") : "")]), g.items.length > 12 ? h("span.soft", null, `and ${g.items.length - 12} more`) : "", h("button.b.quiet", { onclick: async () => { const v = await pickItem("Which item works too?"); if (v && !g.items.includes(v)) { const n = cur(); n[i].items = [...n[i].items, v].sort((a, b) => a - b); set(n); draw(); } } }, "or..."), g.items.length === 1 ? h("button.b.quiet", { onclick: async () => { const v = await pickItem("Use which item instead?", g.items[0]); if (v) { const n = cur(); n[i].items = [v]; set(n); draw(); } } }, "Swap") : ""),
        h("label.c", null, h("input", { type: "checkbox", checked: g.use, onchange: (e) => { const n = cur(); n[i].use = e.target.checked; set(n); } }), "Used up"), h("button.b.quiet.danger", { disabled: l.length < 2, onclick: () => { const n = cur(); n.splice(i, 1); set(n); draw(); } }, "Remove"))),
        h("button.b", { style: "margin-top:12px", onclick: async () => { const v = await pickItem("Which item should it need?"); if (v) { set([...cur(), { items: [v], n: 1, use: true }]); draw(); } } }, "Add an ingredient"));
    };
    draw(); return box;
  }
  function drops(x) {
    const box = h("div.stack"); const base = new Map(x.items.map((d) => [d.item, d]));
    const cur = () => { const m = new Map([...base].map(([k, d]) => [k, { chance: d.chance, min: d.min, max: d.max }])); for (const [k, d] of Object.entries(ch(x)?.drops || {})) d ? m.set(+k, d) : m.delete(+k); return m; };
    const set = (it, d) => { const c = ch(x, true); c.drops ||= {}; const b = base.get(it); if (d ? b && b.chance === d.chance && b.min === d.min && b.max === d.max : !b) delete c.drops[it]; else c.drops[it] = d; if (!Object.keys(c.drops).length) delete c.drops; touched(x); };
    const draw = () => {
      const changed = !!ch(x)?.drops; const cell = (it, d, k, scale, label) => h("input", { inputmode: "decimal", value: +(d[k] * scale).toPrecision(6), "aria-label": label, oninput: (e) => { const v = Number(e.target.value.replace(",", ".")); const n = { ...cur().get(it), [k]: v / scale }; const bad = e.target.value.trim() === "" || !Number.isFinite(v) || v < 0 || (k === "chance" ? v > 100 : !Number.isInteger(v) || v > 10000000 || n.max < n.min); e.target.classList.toggle("bad", bad); if (!bad) set(it, n); } });
      fill(box, h("table", null, h("thead", null, h("tr", null, h("th", null, "Item"), h("th", null, "Chance in percent"), h("th", null, "At least"), h("th", null, "At most"), h("th"))), h("tbody", null, [...cur()].map(([it, d]) => h("tr", null, h("td", null, itemName(it)), h("td", null, cell(it, d, "chance", 100, "Chance of " + itemName(it))), h("td", null, cell(it, d, "min", 1, "At least")), h("td", null, cell(it, d, "max", 1, "At most")), h("td.n", null, h("button.b.quiet.danger", { onclick: () => { set(it, null); draw(); } }, "Remove")))))),
        h("div.row", null, h("button.b", { onclick: async () => { const v = await pickItem("Which item can be found here?"); if (v && !cur().has(v)) { const b = base.get(v); set(v, b ? { chance: b.chance, min: b.min, max: b.max } : { chance: 1, min: 1, max: 1 }); draw(); } } }, "Add an item"), changed ? h("button.b.quiet", { onclick: () => { const c = ch(x); delete c.drops; touched(x); draw(); } }, "Put all back") : ""));
    };
    draw(); return box;
  }
  function drawSheet() {
    if (!sel) { fill(sheet, h("h2", null, changes.size ? "Pick something from the list" : "What do you want to change?"), h("p.soft", null, "Choose on the left, then type a new value. It is saved at once, and a running game picks it up within a second or two."), old.length ? h("div.note.warn", null, h("p", null, `${old.length} changes are about things this version of the game no longer has.`), h("button.b", { onclick: () => { old.forEach((k) => changes.delete(k)); old.length = 0; drawTabs(); drawSheet(); save(); } }, "Remove them")) : ""); return; }
    const x = sel; const any = changes.has(kind + ":" + x.key);
    fill(sheet, h("div.row", null, h("div", { style: "margin-right:auto" }, h("h2", null, kind === "recipe" ? "Recipe for " + nameOf(kind, x) : x.name), h("p.soft.small", null, kind === "recipe" ? (x.stations?.length ? "Made in: " + x.stations.map(itemName).join(", ") : "Made by hand or at a crafting spot. Group: " + x.group) : kind === "player" ? "Counts for every player in this game, also in split screen." : kind === "world" ? "How often and how close animals and monsters appear. New ones only." : kind === "loot" ? "What it can give. Every item is rolled on its own." : kind === "creature" ? x.group + ". Counts for creatures that appear from now on." : subOf(kind, x)))),
      kind === "loot" ? drops(x) : h("div", null, fieldsOf(kind, x).map(([k, m]) => field(x, k, m))), kind === "recipe" ? ingredients(x) : "",
      kind !== "loot" ? h("details", null, h("summary", null, "For scripts"), h("p.small.soft", { style: "margin-top:6px" }, kind === "item" ? h("code", null, `lotl.item("${x.name}")`) : "Name in the game: ", kind === "item" ? "" : h("code", null, x.key))) : ""); sheet.scrollTop = 0;
  }
  async function changeMany() {
    const l = shown(); const count = new Map(); for (const x of l) for (const [k, m] of fieldsOf(kind, x)) if (m.kind === "int" || m.kind === "float" || m.kind === "bool") count.set(k, [m, (count.get(k)?.[1] || 0) + 1]);
    if (!count.size) return toast("Nothing in this list can be changed together", true);
    const f = h("select", { onchange: () => upd() }, [...count].map(([k, [m, n]]) => h("option", { value: k }, `${m.label} (${n})`))); const how = h("select", { onchange: () => upd() }, h("option", { value: "set" }, "Set to"), h("option", { value: "mul" }, "Multiply by")); const v = h("input", { inputmode: "decimal", value: "2", size: 8 }); const yes = h("label.c", null, h("input", { type: "checkbox", checked: true }), "Yes");
    const upd = () => { const b = count.get(f.value)[0].kind === "bool"; how.hidden = v.hidden = b; yes.hidden = !b; }; upd();
    const ok = await dialog(`Change ${l.length} at once`, [h("p.soft", null, "This changes everything in the list as you see it now. Search or pick a group first to change fewer."), h("div.row", null, f, how, v, yes)], [["Cancel", false], ["Change them", () => { const n = Number(v.value.replace(",", ".")); if (!v.hidden && (!v.value.trim() || !Number.isFinite(n) || n < 0)) { toast("Type a number", true); return undefined; } return true; }, "main"]]);
    if (!ok) return; const k = f.value; const m = count.get(k)[0]; const n = Number(v.value.replace(",", ".")); let done = 0;
    for (const x of l) { if (!fieldsOf(kind, x).some(([a]) => a === k) || x.f[k] == null) continue; let nv = m.kind === "bool" ? yes.firstChild.checked : how.value === "mul" ? x.f[k] * n : n; if (m.kind !== "bool") nv = Math.min(m.max, Math.max(m.min, m.kind === "int" ? Math.round(nv) : +nv.toPrecision(6))); const c = ch(x, true); c.set ||= {}; if (nv === x.f[k]) delete c.set[k]; else (c.set[k] = nv), done++; if (!Object.keys(c.set).length) delete c.set; tidy(x); }
    drawTabs(); drawList(); drawSheet(); save(); toast(`${done} changed`);
  }
  const el = h("div.page.full", null, modHead(id, info, status), h("div.split", null, h("div.col", null, h("div", null, q), h("div.row", { style: "flex-wrap:nowrap" }, grp, h("label.c.small", { style: "white-space:nowrap" }, only, "Changed only")), list, many), h("div.col", null, tabs, sheet)));
  q.style.width = "100%"; grp.style.flex = "1"; start(); drawStatus(); sheet.style.flex = "1";
  return { el, update: drawStatus, leave: flush };
}

function tail(id) {
  const box = h("div.tail", { tabindex: 0, "aria-label": "Log of this mod" }); const names = new Set([id]);
  const draw = () => { const l = LOG.filter((x) => names.has(x.mod) || (x.bad && x.text.includes("/" + id + "/"))).slice(-80); fill(box, l.length ? l.map((x) => h("div", { class: x.bad ? "badt" : "" }, `${x.t}  ${x.text}`)) : h("span.soft", null, "What this mod writes to the log shows up here while the game runs.")); box.scrollTop = 1e9; };
  draw(); logSubs.add(draw); return { box, stop: () => logSubs.delete(draw) };
}
async function scriptPage(id, r) {
  let file = null, stamp = "", dirty = false, ed; const files = r.files.filter((f) => !/\/(lotl|tweaks)\.lua$/.test(f)); const status = h("span.small", { role: "status" }); const host = h("div.cm-host"); const t = tail(id);
  const say = (s, c) => { status.textContent = s; status.className = "small " + (c || "soft"); };
  const reload = h("button.b.main", { onclick: () => run() }, "Save and reload"); const saveB = h("button.b", { onclick: () => save() }, "Save"); const can = () => linked() && !mod(id)?.restart;
  const load = async (f) => { const d = await api("GET", `mods/${id}/file?path=${encodeURIComponent(f)}`); file = f; stamp = d.stamp; host.replaceChildren(); ed?.view.destroy(); ed = editor(host, d.text.replace(/\r\n/g, "\n"), { save, run, change: () => { if (!dirty) { dirty = true; say("Not saved yet", "warnt"); } } }); dirty = false; say(""); };
  async function save() {
    try { const d = await api("PUT", `mods/${id}/file`, { path: file, text: ed.text(), stamp }); stamp = d.stamp; dirty = false; const e = syntaxError(ed.text()); say(e ? `Saved, but line ${e.line} has a mistake: ${e.text}` : "Saved", e ? "badt" : "soft"); return !e; }
    catch (e) {
      if (e.status === 409) { const w = await dialog("The file changed outside the Mod Kit", h("p", null, "Another program saved this file while you had it open here. Which version do you want?"), [["Use the other one", "theirs"], ["Keep mine", "mine", "main"]]); if (w === "theirs") await load(file); else if (w === "mine") { stamp = (await api("GET", `mods/${id}/file?path=${encodeURIComponent(file)}`)).stamp; return save(); } return false; }
      say("Not saved: " + e.message, "badt"); return false;
    }
  }
  async function run() { if (!(await save())) return; if (!can()) return say(linked() || S.running ? "Saved. Restart the game to load this mod" : "Saved. It loads when the game starts"); if (await act(() => api("POST", `mods/${id}/reload`))) say("Reloaded in the game", "good"); }
  const pick = files.length > 1 ? h("select", { "aria-label": "File", onchange: async (e) => { if (dirty) await save(); load(e.target.value); } }, files.map((f) => h("option", { value: f }, f.replace("Scripts/", "")))) : null;
  const cmds = h("div.cmds"); const q = h("input", { type: "search", placeholder: "Search commands", "aria-label": "Search commands", oninput: () => drawC() }); q.style.width = "100%";
  const drawC = () => fill(cmds, CMDS.map(([g, l]) => { const s = l.filter((c) => hit(q.value, c[0].replace(/[^a-z]/gi, " "), c[1], g)); return s.length ? [h("h3", null, g), s.map(([sig, d, ins]) => h("button", { title: "Put it in the script", onclick: () => ed.insert(ins) }, h("code", null, sig), h("span.small", null, d)))] : ""; })); drawC();
  const el = h("div.page.full", null, modHead(id, r.info, status, [pick, saveB, reload]), h("div.split.code", null, h("div.col", null, host, t.box), h("div.col", null, q, cmds)));
  await load(files.includes("Scripts/main.lua") ? "Scripts/main.lua" : files[0]); const update = () => { reload.hidden = !can(); saveB.classList.toggle("main", !can()); if (!dirty && !status.textContent && mod(id)?.restart) say("Restart the game to load this mod", "warnt"); }; update();
  const warn = (e) => { if (dirty) e.preventDefault(); }; addEventListener("beforeunload", warn);
  return { el, update, leave: async () => { t.stop(); removeEventListener("beforeunload", warn); if (dirty) await save(); } };
}

/* ---------------------------------------------------------------- game data */
let REF = null;
async function dataPage() {
  REF ||= await api("GET", "reference"); let tab = "item", sort = null, dir = 1; const q = h("input", { type: "search", placeholder: "Search", "aria-label": "Search", oninput: () => draw() }); const tabs = h("div.tabs", { role: "tablist" }); const body = h("div.scroll.data"); q.style.width = "300px";
  const T = [...TABS.slice(0, 5).map((t) => [t[0], t[1]]), ["code", "Classes and functions"]]; let cls = null;
  const copy = (s) => act(async () => navigator.clipboard.writeText(s), "Copied: " + s);
  const col = { item: [["name", "Name"], ["id", "ID"], ["group", "Group"], ["AttackDamage", "Damage"], ["AttackSpeed", "Seconds per swing"], ["MaxItemStack", "Stack"], ["MaxDurability", "Durability"]], creature: [["name", "Name"], ["group", "Group"], ["BaseMaxHealth", "Health"], ["WalkSpeed", "Walks"], ["SprintSpeed", "Runs"], ["AttacksPlayerOnSight", "Attacks on sight"], ["Tamable", "Can be tamed"]], spell: [["name", "Name"], ["ManaCost", "Mana"], ["WandLevel", "Wand level"], ["ChargingTime", "Charging, seconds"]], recipe: [["name", "Makes"], ["ProducedItemAmount", "Amount"], ["sub", "Needs"], ["group", "Group"]], loot: [["name", "Where"], ["group", "Group"], ["sub", "Items"]] };
  const get = (x, k) => k === "name" ? nameOf(tab, x) : k === "sub" ? (tab === "loot" ? x.items.map((d) => `${itemName(d.item)} ${+(d.chance * 100).toPrecision(3)}% (${d.min}${d.max !== d.min ? " to " + d.max : ""})`).join(", ") : subOf(tab, x)) : k in x ? x[k] : k === "AttackDamage" ? x.f.AttackDamage ?? x.f.Damage ?? x.f.MaxDamage : x.f?.[k];
  function draw() {
    fill(tabs, T.map(([k, l]) => h("button", { role: "tab", "aria-selected": String(k === tab), onclick: () => { tab = k; sort = null; dir = 1; draw(); } }, l)));
    if (tab === "code") return code();
    let l = rows(tab).filter((x) => hit(q.value, nameOf(tab, x), subOf(tab, x), x.key, "" + (x.id ?? ""))); if (sort) l = [...l].sort((a, b) => { const [p, r] = [get(a, sort), get(b, sort)]; return (p == null) - (r == null) || (typeof p === "string" ? p.localeCompare(r) : p - r) * dir; });
    const first = l[0] || rows(tab)[0]; const isN = (k) => k !== "name" && k !== "sub" && k !== "group" && typeof get(first, k) !== "string";
    fill(body, h("p.soft.small", { style: "margin-bottom:6px" }, `${l.length} shown. Click a name to copy it for a script.`), h("table", null, h("thead", null, h("tr", null, col[tab].map(([k, t]) => h("th", { class: isN(k) ? "n" : "" }, h("button", { onclick: () => { dir = sort === k ? -dir : isN(k) ? -1 : 1; sort = k; draw(); } }, t, sort === k ? (dir > 0 ? " ↑" : " ↓") : ""))))), h("tbody", null, l.map((x) => h("tr", null, col[tab].map(([k]) => h("td", { class: isN(k) ? "n" : "" }, k === "name" ? h("button.b.quiet", { style: "padding:2px 0 0;white-space:normal;text-align:left", onclick: () => copy(tab === "item" || tab === "creature" ? nameOf(tab, x) : tab === "recipe" ? x.key : nameOf(tab, x)) }, get(x, k)) : num(get(x, k)))))))));
  }
  function code() {
    const s = q.value.trim(); const m = REF.classes.map((c) => ({ c, p: c.props.filter((p) => hit(s, p[0])), f: c.fns.filter((f) => hit(s, f.n)), n: hit(s, c.n) })).filter((x) => !s || x.n || x.p.length || x.f.length); if (!m.some((x) => x.c === cls)) cls = (s ? m[0]?.c : null) || m.find((x) => x.c.n === "PlayerCharacter")?.c || m[0]?.c;
    const parents = []; for (let c = cls; c; c = REF.classes.find((x) => x.n === c.sup)) parents.push(c); const mine = (l, n) => (s && !hit(s, cls.n) ? l.filter((x) => hit(s, n(x))) : l);
    const call = (c, f) => { const a = f.p.map((p) => p[0]).join(", "); return f.s ? `lotl.find("/Script/${c.m === "Voxels" ? "Voxel" : "LayOfTheLand"}.Default__${c.n}"):${f.n}(${a})` : `object:${f.n}(${a})`; };
    fill(body, h("div.split", { style: "height:100%" }, h("div.list", null, m.map((x) => h("button", { "aria-selected": String(x.c === cls), onclick: () => { cls = x.c; code(); } }, x.c.n, h("small", null, s && !x.n ? `${x.p.length + x.f.length} hits` : x.c.sup ? "Kind of " + x.c.sup : "")))),
      cls ? h("div.sheet", null, h("h2.mono", null, cls.n), h("p.soft.small", null, "These are the names inside the game, read from its files. Click one to copy it."), parents.map((c, i) => { const ps = mine(c.props, (p) => p[0]), fs = mine(c.fns, (f) => f.n); return ps.length || fs.length ? h("div.stack", null, i ? h("h3", null, "From ", c.n) : "", ps.length ? h("table", null, h("tbody", null, ps.map((p) => h("tr", null, h("td", null, h("button.b.quiet.mono", { style: "padding:1px 0", onclick: () => copy(p[0]) }, p[0])), h("td.soft.mono", null, p[1]))))) : "", fs.length ? h("table", null, h("tbody", null, fs.map((f) => h("tr", null, h("td", null, h("button.b.quiet.mono", { style: "padding:1px 0;white-space:normal;text-align:left;display:inline", onclick: () => copy(call(c, f)) }, f.n, h("span.soft", null, `(${f.p.map((p) => p.join(": ")).join(", ")})`, f.r ? " gives " + f.r : "")))))) ) : "") : ""; })) : h("div.empty", null, "Nothing fits your search.")));
  }
  draw(); return { el: h("div.page.full", null, h("div.head", null, h("h1", null, "Game data"), q), h("div.col", null, tabs, body)), update() {} };
}

/* ---------------------------------------------------------------- live game */
function livePage() {
  let giveId = 8, ed; const out = h("div.answers", { role: "log" }); const el = h("div.page"); let was = null; const hist = [];
  const run = async (code, label) => { const mine = [label || code, null]; hist.push(mine); draw(); try { mine[1] = await api("POST", "live", { code }); } catch (e) { mine[1] = { ok: false, text: cap(e.message) }; } draw(); };
  const draw = () => { fill(out, hist.length ? hist.slice(-60).map(([q, r]) => [h("b", null, q.length > 300 ? q.slice(0, 300) + "..." : q), "\n", r ? h("span", { class: r.ok ? "" : "badt" }, r.text || (r.ok ? "Done" : "")) : h("span.soft", null, "..."), "\n"]) : h("span.soft", null, "Answers from the game show up here.")); out.scrollTop = 1e9; };
  const b = (t, code) => h("button.b", { onclick: () => run(code, t) }, t);
  const build = () => {
    const n = h("input", { inputmode: "numeric", value: "1", "aria-label": "How many", style: "width:74px" }); const pick = h("button.pick", { style: "flex:1 1 180px", onclick: async () => { const v = await pickItem("Which item?", giveId); if (v) { giveId = v; pick.textContent = itemName(v); } } }, itemName(giveId)); const cr = h("select", { style: "flex:1 1 180px", "aria-label": "Creature" }, G.data.creatures.map((c) => h("option", { value: c.key }, c.name)).sort((a, b) => a.textContent.localeCompare(b.textContent)));
    const host = h("div.cm-host", { style: "height:190px;flex:none" }); const world = !!S.link.world;
    fill(el, h("h1", null, "Live game"), world ? null : h("div.note", null, h("p", null, "Open a world in the game. Most of this needs one.")), h("p.soft", null, "For testing in your own worlds. Give yourself things and see values while the game runs."),
      h("div.live", null, h("section", null, h("h2", null, "Give me"), h("div.row", null, pick, n, h("button.b.main", { onclick: () => { const c = parseInt(n.value, 10); if (!(c >= 1 && c <= 1000000)) return toast("Type a number from 1 to 1000000", true); run(`return lotl.give(${giveId}, ${c}) .. " given"`, `Give ${c} ${itemName(giveId)}`); } }, "Give"))),
        h("section", null, h("h2", null, "Creature"), h("div.row", null, cr, h("button.b.main", { onclick: () => run(`return lotl.spawn(${JSON.stringify(cr.value)}) and "It is in front of you" or "There was no room for it"`, "Make " + cr.selectedOptions[0].textContent) }, "Make it appear"))),
        h("section", null, h("h2", null, "Time of day"), h("div.row", null, b("Morning", "lotl.setTime(700)"), b("Noon", "lotl.setTime(1200)"), b("Evening", "lotl.setTime(1800)"), b("Night", "lotl.setTime(2300)"), b("Stop", "lotl.stopTime(true)"), b("Go on", "lotl.stopTime(false)"))),
        h("section", null, h("h2", null, "You"), h("div.row", null, b("Heal", "lotl.heal() return \"Health \" .. lotl.player().Health"), b("Where am I?", "local p = lotl.position() return string.format(\"{ X = %.0f, Y = %.0f, Z = %.0f }\", p.X, p.Y, p.Z)"), b("What do I look at?", "local at = lotl.look() if not at then return \"Nothing close enough\" end at.Z = at.Z - 5 local v = lotl.voxelAt(at) return string.format(\"%s (voxel %d) at { X = %.0f, Y = %.0f, Z = %.0f }\", lotl.voxelName(v) or \"unknown\", v, at.X, at.Y, at.Z)"), b("What do I hold?", "local id = lotl.held() return id == 0 and \"Nothing\" or lotl.itemName(id) .. \", ID \" .. id")))),
      h("section.stack", null, h("div.row", null, h("h2", { style: "margin-right:auto" }, "Try a script"), h("span.soft.small", null, "Ctrl+Enter runs it"), h("button.b.main", { onclick: () => run(ed.text()) }, "Run")), host, out));
    ed = editor(host, ed ? ed.text() : "lotl.message(\"Hello from the Mod Kit\")\nreturn lotl.position()", { run: () => run(ed.text()) }); draw();
  };
  const update = () => {
    const k = linked() ? (S.link.world ? "world" : "menu") : "no"; if (k === was) return; was = k; if (k !== "no") return build();
    ed = null; fill(el, h("h1", null, "Live game"), h("p", null, "Here you can give yourself items, make creatures appear, change the time and run scripts while the game is open."), h("div.mods", null, [[S.loader?.installed && !S.loader.off && S.helper?.installed, "The mod loader and the helper are installed", () => go("setup")], [S.running, "The game is running"], [false, "The helper in the game answers"]].map(([ok, t, fix]) => h("div.mod", null, h("span.tick", { class: ok ? "ok" : "" }, ok ? "✓" : ""), h("span", null, t), !ok && fix ? h("button.b", { onclick: fix }, "Go to Set up") : h("span")))), h("p.soft", null, S.running ? "If the game was already open when you installed the helper, restart it once." : "Start the game and this page wakes up by itself."));
  };
  update(); return { el, update };
}

/* ---------------------------------------------------------------- log */
function logPage() {
  const box = h("div.log", { role: "log", tabindex: 0 }); const who = h("select", { "aria-label": "Mod", onchange: () => draw() }); const bad = h("input", { type: "checkbox", onchange: () => draw() }); const all = h("input", { type: "checkbox", onchange: () => draw() });
  const shown = () => LOG.filter((x) => (all.checked || x.mod || x.bad) && (!who.value || x.mod === who.value) && (!bad.checked || x.bad));
  const draw = () => { const v = who.value; const names = [...new Set(LOG.map((x) => x.mod).filter(Boolean))].sort(); fill(who, h("option", { value: "" }, "All mods"), names.map((n) => h("option", { value: n, selected: n === v }, n))); const end = box.scrollTop + box.clientHeight > box.scrollHeight - 40; const l = shown().slice(-1500); fill(box, l.length ? l.map((x) => h("div", { class: x.bad ? "badt" : "" }, h("span", null, x.t), h("span", null, x.mod), h("span", null, x.text))) : h("span.soft", null, LOG.length ? "No mod has written anything that fits." : "The log is empty. It fills up when the game starts with the mod loader.")); if (end) box.scrollTop = 1e9; };
  draw(); logSubs.add(draw); setTimeout(() => (box.scrollTop = 1e9));
  return { el: h("div.page.full", null, h("div.head", null, h("h1", null, "Log"), who, h("label.c", null, bad, "Only problems"), h("label.c", null, all, "Also the loader's own lines"), h("button.b", { onclick: () => act(() => navigator.clipboard.writeText(shown().map((x) => `${x.t} ${x.mod ? "[" + x.mod + "] " : ""}${x.text}`).join("\n")), "Log copied") }, "Copy")), box), update() {}, leave: () => logSubs.delete(draw) };
}

/* ---------------------------------------------------------------- set up */
function setupPage() {
  const el = h("div.page"); let last = "";
  const step = (state, title, text, btn) => h("div.step", null, h("span.tick", { class: state, "aria-hidden": "true" }, state === "ok" ? "✓" : state === "no" ? "!" : ""), h("div", null, h("h2", null, title), h("p.soft", null, text)), h("div.row", null, btn || ""));
  const update = () => {
    const k = JSON.stringify([S.game, S.loader, S.fix, S.helper, S.running, linked()]); if (k === last) return; last = k; const g = S.game, L = S.loader || {}, path = h("input", { value: g.path || "", placeholder: "C:\\...\\steamapps\\common\\Lay of the Land", style: "flex:1 1 380px", "aria-label": "Folder of the game" }); const again = S.running && !linked() ? " Restart the game to load it." : "";
    fill(el, h("h1", null, "Set up"), ready() ? h("div.note.good", null, h("p", null, "Everything is in place." + again)) : null, h("div", null,
      step(g.found ? "ok" : "no", "The game", g.found ? h("span.mono", null, g.path) : "The Mod Kit could not find Lay of the Land. In Steam, right-click the game, choose Manage, then Browse local files, and paste the address of that folder below."), 
      g.found ? step(L.installed ? "ok" : "no", "Mod loader (UE4SS)", L.installed ? `Installed${L.version ? ", " + L.version : ""}.` : "Loads the mods into the game. Get UE4SS_v4.0.0.zip from its page (not the one that starts with zDEV), then install the zip here.", L.installed ? null : [h("button.b", { onclick: () => act(() => api("POST", "link", { url: L.url })) }, "Open its page"), h("button.b.main", { onclick: () => zipInput.click() }, "Install the zip")]) : "",
      g.found ? step(S.fix.installed ? "ok" : L.installed ? "no" : "", "Crash fix", S.fix.fits ? "A small file for the loader. Without it, UE4SS v4.0.0 crashes this game at the main menu." : "The game has been updated and this fix no longer fits it. If the game crashes at the main menu, use \"Play without mods\" below and look for a new version of the Mod Kit.", S.fix.installed || !L.installed ? null : h("button.b.main", { onclick: () => act(() => api("POST", "setup/fix"), "Installed") }, "Install")) : "",
      g.found ? step(S.helper.installed && S.helper.current ? "ok" : L.installed ? "no" : "", "Helper", "A small mod that connects this window to the running game: live changes, testing, reloading." + again, !L.installed || (S.helper.installed && S.helper.current) ? null : h("button.b.main", { onclick: () => act(() => api("POST", "setup/helper"), S.running ? "Installed. Restart the game to load it" : "Installed") }, S.helper.installed ? "Update" : "Install")) : "",
      g.found && !g.known ? step(g.list === "game" ? "ok" : "no", "Item list", g.list === "game" ? "Read from your version of the game." : `The built-in list is from the version of ${g.knownName}, and yours is a different one. The helper can read the list from your game: press the button, then open a world.`, h("button.b", { onclick: () => act(() => api("POST", "setup/list"), "Asked. Open a world in the game") }, g.list === "game" ? "Read it again" : "Read it from my game")) : ""),
      h("details", { open: !g.found }, h("summary", null, g.found ? "Use the game in another folder" : "Folder of the game"), h("div.row", { style: "margin-top:10px" }, path, h("button.b", { onclick: () => act(() => api("POST", "setup/game", { path: path.value }), "Found the game") }, "Use this folder"))),
      L.installed ? h("div.stack", null, h("h2", null, "Play without mods"), h("div.row", null, h("button.sw", { role: "switch", "aria-checked": String(!!L.off), "aria-label": "Play without mods", disabled: S.running, onclick: () => act(() => api("POST", "setup/off", { off: !L.off }), L.off ? "Mods are on again" : "The game now starts without any mods") }), h("p", null, S.running ? "Close the game to change this." : "Switches the mod loader off without removing anything. Good for checking whether a mod causes a problem."))) : "",
      h("p.soft.small", null, `LOTL Mod Kit ${S.version}. An unofficial fan tool, not made by the game's developer. `, h("a", { href: "#", onclick: (e) => { e.preventDefault(); act(() => api("POST", "link", { url: "https://github.com/csdave420/Lay-OF-Land-SERVER" })); } }, "Its page on GitHub"), ". ", h("a", { href: "/licenses.txt", target: "_blank" }, "Free components it uses")));
  };
  update(); return { el, update };
}

/* ---------------------------------------------------------------- moving between pages */
const PAGES = { mods: modsPage, mod: modPage, data: dataPage, live: livePage, log: logPage, setup: setupPage }; let turn = 0;
async function route() {
  const my = ++turn; const [name, id] = (location.hash.slice(1) || "mods").split("/"); if (page?.leave) await page.leave(); if (my !== turn) return;
  let p; try { p = await (PAGES[name] || modsPage)(id); } catch (e) { toast(e.message, true); if (name !== "mods") return go("mods"); return; }
  if (my !== turn) { p.leave?.(); return; } page = p; fill(main, p.el); main.scrollTop = 0; drawNav(); p.update?.();
}
async function gotState(s) {
  const list = (x) => x && JSON.stringify([x.game.path, x.game.list, x.game.known]); const changed = S && list(S) !== list(s); S = s; if (changed) await loadCatalog().catch(() => {});
  drawNav(); page?.update?.();
}
async function begin() {
  S = await api("GET", "state"); await loadCatalog(); LOG.push(...(await api("GET", "log").catch(() => [])));
  if (!location.hash && !S.game.found) history.replaceState(null, "", "#setup"); else if (!location.hash && !S.loader?.installed) history.replaceState(null, "", "#setup");
  addEventListener("hashchange", route); await route();
  const ev = new EventSource("/api/events"); ev.addEventListener("state", (e) => gotState(JSON.parse(e.data)));
  ev.addEventListener("log", (e) => { LOG.push(...JSON.parse(e.data)); if (LOG.length > 6000) LOG.splice(0, 2000); logSubs.forEach((f) => f()); }); ev.addEventListener("newlog", () => { LOG.length = 0; logSubs.forEach((f) => f()); });
  let lost; ev.onerror = () => { lost ||= setTimeout(() => toast("The Mod Kit has been closed. Start LOTLModKit.exe again.", true), 4000); }; ev.onopen = () => { clearTimeout(lost); lost = null; };
}
let drag = 0; const files = (e) => [...(e.dataTransfer?.types || [])].includes("Files");
addEventListener("dragenter", (e) => { if (files(e)) { drag++; document.documentElement.classList.add("drop"); } }); addEventListener("dragleave", (e) => { if (files(e) && --drag <= 0) document.documentElement.classList.remove("drop"); });
addEventListener("dragover", (e) => { if (files(e)) e.preventDefault(); }); addEventListener("drop", (e) => { if (!files(e)) return; e.preventDefault(); drag = 0; document.documentElement.classList.remove("drop"); openZip(e.dataTransfer.files[0]); });
addEventListener("keydown", (e) => { if ((e.ctrlKey || e.metaKey) && e.key === "s") e.preventDefault(); });
begin().catch((e) => toast(e.message, true));
