-- lotl.lua: helper for Lay of the Land mods, version 1.0
-- Written by LOTL Mod Kit. Your mod has its own copy, so it also works on PCs without the Mod Kit.
-- Don't edit this file: the Mod Kit replaces it when there is a newer one. Write your mod in main.lua.
--
-- Positions are tables: { X = , Y = , Z = }. 100 is one metre.
-- "player" can be left out everywhere: it then means the first player.

local lotl = { version = "1.0" }
local DIR = LOTL_MODDIR or (debug.getinfo(1, "S").source:gsub("^@", ""):gsub("[/\\][Ss]cripts[/\\][^/\\]+$", "") .. "/")
local NAME = LOTL_MODNAME or DIR:match("([^/\\]+)[/\\]$") or "Mod"
lotl.folder, lotl.name = DIR, NAME

---------------------------------------------------------------- messages and errors
function lotl.log(...)
    local t = table.pack(...); for i = 1, t.n do t[i] = tostring(t[i]) end
    print("[" .. NAME .. "] " .. table.concat(t, " ") .. "\n")
end
local failed = {}
local function try(what, fn, ...)                                           -- one broken part must not stop the rest of the mod, or the game
    local r = table.pack(xpcall(fn, function(e) return tostring(e) .. "\n" .. debug.traceback("", 2) end, ...))
    if r[1] then return table.unpack(r, 2, r.n) end
    local msg = tostring(r[2]); local short = msg:match("^[^\n]*")
    failed[short] = (failed[short] or 0) + 1
    if failed[short] <= 3 then lotl.log("ERROR in " .. what .. ": " .. (failed[short] == 1 and msg:gsub("%s+$", "") or short)) end
    if failed[short] == 3 then lotl.log("(this error keeps happening, so it is not shown again)") end
end
lotl.try = try

---------------------------------------------------------------- finding things in the game
local function ok(o) return o ~= nil and (type(o) == "userdata" or type(o) == "table") and o.IsValid ~= nil and o:IsValid() == true end
lotl.valid = ok
local statics = {}
local function static(path)                                                -- an object by its full name
    local o = statics[path]; if ok(o) then return o end
    o = StaticFindObject(path); if not ok(o) then return nil end
    if path:sub(1, 8) == "/Script/" then statics[path] = o end              -- only these stay loaded for good; the rest is looked up again
    return o
end
lotl.find = static
local cached, cachedAt = nil, -1
function lotl.game()
    if os.clock() - cachedAt > 0.2 or not ok(cached) then cached, cachedAt = FindFirstOf("MainGameMode"), os.clock() end
    return ok(cached) and cached or nil
end
local function need(o, what) if not o then error((what or "this") .. " needs a loaded world", 3) end; return o end
function lotl.players()
    local gm, t = lotl.game(), {}
    if not gm or gm:IsGameLoaded() ~= true then return t end
    local list = gm.PlayerCharacters
    for i = 1, #list do if ok(list[i]) then t[#t + 1] = list[i] end end    -- never read past the end: that would make the game's list longer
    return t
end
function lotl.player(n) return lotl.players()[n or 1] end
function lotl.inWorld() return lotl.player() ~= nil end
function lotl.items() local gm = lotl.game(); local im = gm and gm.ItemManager; return ok(im) and im or nil end
function lotl.world(player) local p = player or lotl.player(); local w = p and p.MainVoxelWorld; return ok(w) and w or nil end
function lotl.worldName() local gi = FindFirstOf("MainGameInstance"); return ok(gi) and gi.WorldName:ToString() or nil end

-- shows a message on the player's screen, and writes it to the log
function lotl.message(text, player)
    lotl.log(text); local p = player or lotl.player(); local lib = static("/Script/Engine.Default__KismetTextLibrary")
    if p and lib then p:AddNotification(lib:Conv_StringToText(tostring(text)), {}) end
end

---------------------------------------------------------------- when things happen
local function every(ms, fn)
    local busy = false
    local function run() if busy then return end; busy = true; fn(); busy = false end
    if LoopInGameThreadWithDelay then return LoopInGameThreadWithDelay(ms, run) end
    LoopAsync(ms, function() ExecuteInGameThread(run); return false end)
end
-- runs fn again and again, every ms milliseconds, while you are in a world
function lotl.every(ms, fn) every(ms, function() if lotl.inWorld() then try("lotl.every", fn) end end) end
-- runs fn once, after ms milliseconds
function lotl.after(ms, fn)
    local function run() try("lotl.after", fn) end
    if ExecuteInGameThreadWithDelay then ExecuteInGameThreadWithDelay(ms, run) else ExecuteWithDelay(ms, function() ExecuteInGameThread(run) end) end
end
local enter, leave, here = {}, {}, 0
-- runs fn(player) each time a world has finished loading
function lotl.onWorld(fn) enter[#enter + 1] = fn end
-- runs fn() each time you leave a world
function lotl.onLeave(fn) leave[#leave + 1] = fn end
every(500, function()
    local p = try("finding the player", lotl.player); local a = p and p:GetAddress() or 0
    if a == here then return end
    if here ~= 0 then for _, fn in ipairs(leave) do try("lotl.onLeave", fn) end end
    here = a
    if a ~= 0 then for _, fn in ipairs(enter) do try("lotl.onWorld", fn, p) end end
end)
-- lotl.key("F5", fn) or lotl.key("CTRL+G", fn). Does nothing while a menu or a text box is open.
local MODS = { CTRL = "CONTROL", CONTROL = "CONTROL", SHIFT = "SHIFT", ALT = "ALT" }
function lotl.key(combo, fn)
    local mods, key = {}, nil
    for part in combo:upper():gmatch("[^%+%s]+") do
        if MODS[part] then mods[#mods + 1] = ModifierKey[MODS[part]] else key = Key[part] or Key[({ ["0"] = "ZERO", ["1"] = "ONE", ["2"] = "TWO", ["3"] = "THREE", ["4"] = "FOUR", ["5"] = "FIVE", ["6"] = "SIX", ["7"] = "SEVEN", ["8"] = "EIGHT", ["9"] = "NINE" })[part] or ""] end
    end
    if not key then lotl.log("ERROR: there is no key called " .. combo); return end
    local function run() ExecuteInGameThread(function()
        local p = lotl.player(); if not p then return end
        local ui = p.PlayerUIState; if type(ui) == "number" and ui ~= 0 then return end
        try("key " .. combo, fn, p)
    end) end
    if #mods > 0 then RegisterKeyBind(key, mods, run) else RegisterKeyBind(key, run) end
end

---------------------------------------------------------------- items
local names, namesFor
local function plain(s) return (tostring(s):lower():gsub("[^%w]", "")) end
local function index()
    local im = need(lotl.items(), "looking up an item"); local a = im:GetAddress()
    if namesFor == a then return names end
    names, namesFor = {}, a; local list = im.ItemDataAssets
    for i = 1, #list do
        local it = list[i]
        if ok(it) then
            local key = it:GetFName():ToString()
            names[plain(key)] = i - 1; names[plain(key:gsub("^DA_", ""))] = i - 1
            local n = plain(it.ItemName:ToString()); if n ~= "" and not names[n] then names[n] = i - 1 end
        end
    end
    return names
end
-- the ID number of an item. Takes its name ("Copper Sword") or an ID.
function lotl.itemId(item)
    if math.type(item) == "integer" then return item end
    local id = index()[plain(item)]; if not id then error('there is no item called "' .. tostring(item) .. '"', 2) end
    return id
end
-- the item's data: damage, stack size and so on. See "Game data" in the Mod Kit for the names.
function lotl.item(item)
    local id = lotl.itemId(item); local list = need(lotl.items(), "lotl.item").ItemDataAssets
    if id < 1 or id >= #list then return nil end
    return ok(list[id + 1]) and list[id + 1] or nil
end
function lotl.itemName(id) local it = lotl.item(id); return it and it.ItemName:ToString() or nil end
local function slots(p) return p.Inventory, #p.Inventory.Inventory.InventorySlots end
-- how many of an item the player has
function lotl.count(item, player)
    local p, id, n = need(player or lotl.player(), "lotl.count"), lotl.itemId(item), 0; local inv, size = slots(p)
    for i = 0, size - 1 do if inv:IsInventorySlotEmpty(i) == false and inv:GetItemID(i) == id then n = n + inv:GetItemStack(i) end end
    return n
end
-- gives items. Returns how many fitted in.
function lotl.give(item, count, player)
    local p, id = need(player or lotl.player(), "lotl.give"), lotl.itemId(item); local data = lotl.item(id)
    if not data then error("there is no item with ID " .. id, 2) end
    local left, max, given = math.max(1, math.floor(count or 1)), math.max(1, data.MaxItemStack), 0
    while left > 0 do
        local n = math.min(left, max); local before = lotl.count(id, p)
        p.Inventory:AddItemToInventory({ ItemID = id, ItemStack = n, Durability = data.MaxDurability }, false, 0)
        local got = lotl.count(id, p) - before; given, left = given + got, left - n
        if got < n then break end                                           -- full
    end
    if given > 0 then p:AddItemPickupNotification(id, given) end
    return given
end
-- takes items away. Returns how many it took.
function lotl.take(item, count, player)
    local p, id = need(player or lotl.player(), "lotl.take"), lotl.itemId(item); local inv, size = slots(p); local left = count or 1
    for i = 0, size - 1 do
        if left <= 0 then break end
        if inv:IsInventorySlotEmpty(i) == false and inv:GetItemID(i) == id then
            local n = math.min(left, inv:GetItemStack(i)); inv:RemoveItemFromInventorySlot(i, n, false); left = left - n
        end
    end
    return (count or 1) - left
end
-- the ID of the item in the player's hand, 0 for nothing
function lotl.held(player) return need(player or lotl.player(), "lotl.held").EquippedItemID end

---------------------------------------------------------------- the player
function lotl.position(player) local l = need(player or lotl.player(), "lotl.position"):K2_GetActorLocation(); return { X = l.X, Y = l.Y, Z = l.Z } end
-- the spot this far in front of the player, 3 metres if you leave it out
function lotl.inFront(distance, player)
    local p = need(player or lotl.player(), "lotl.inFront"); local l, yaw, d = lotl.position(p), math.rad(p:K2_GetActorRotation().Yaw), distance or 300
    return { X = l.X + math.cos(yaw) * d, Y = l.Y + math.sin(yaw) * d, Z = l.Z }
end
-- what the player looks at within reach: the position and the direction of the surface, or nil
function lotl.look(player)
    local p, hit = need(player or lotl.player(), "lotl.look"), {}
    if p:TraceForward(3, hit) ~= true or not hit.ImpactPoint then return nil end
    local a, n = hit.ImpactPoint, hit.ImpactNormal or { X = 0, Y = 0, Z = 1 }
    return { X = a.X, Y = a.Y, Z = a.Z }, { X = n.X, Y = n.Y, Z = n.Z }
end
function lotl.teleport(to, player)
    local p = need(player or lotl.player(), "lotl.teleport"); local r = p:K2_GetActorRotation(); local turn = { Pitch = 0, Yaw = r.Yaw, Roll = 0 }; local l = lotl.position(p)
    local far = math.abs(to.X - l.X) + math.abs(to.Y - l.Y) > 5000
    if far then p:StartTeleport({ X = to.X, Y = to.Y, Z = to.Z }, turn)      -- the way portals do it: waits until the ground there has loaded
    else p:K2_TeleportTo({ X = to.X, Y = to.Y, Z = to.Z }, turn) end
end
-- adds health, all of it if you leave out the amount
function lotl.heal(amount, player) local p = need(player or lotl.player(), "lotl.heal"); p.Health = math.min(p.MaxHealth, p.Health + math.floor(amount or p.MaxHealth)) end

---------------------------------------------------------------- the world
-- time of day: 0 is midnight, 600 is 6:00, 1200 is noon, 2400 is midnight again
local function sky() local s = need(lotl.game(), "the time of day").SkyDome; return need(ok(s) and s or nil, "the time of day") end
function lotl.time() return sky():GetTimeOfDay() end
function lotl.setTime(t) sky():SetTimeOfDay((t + 0.0) % 2400) end
function lotl.stopTime(stop) sky():SetAnimateTimeOfDay(stop == false) end
-- makes a creature. "Deer", "Bear", "Skeleton Archer" and so on, see "Game data" in the Mod Kit
function lotl.spawn(creature, at)
    local gm = need(lotl.game(), "lotl.spawn"); local ai, id = gm.AIManager, nil; local want = plain(creature)
    ai.AICharacterClasses:ForEach(function(k) local n = k:get():ToString(); if plain(n) == want then id = n; return true end end)
    if not id then error('there is no creature called "' .. tostring(creature) .. '"', 2) end
    local c = ai:SpawnAICharacter(true, at or lotl.inFront(400), { Pitch = 0, Yaw = 0, Roll = 0 }, id, false)
    return ok(c) and c or nil
end
local function vt() return need(static("/Script/Voxel.Default__VoxelTools"), "changing the ground"), need(lotl.world(), "changing the ground") end
local function cell(w, at) local v = w:GlobalToVoxel(at); return { X = v.X, Y = v.Y, Z = v.Z } end
-- the number of the voxel at a position. lotl.voxelName turns it into a name.
function lotl.voxelAt(at) local t, w = vt(); return t:GetVoxelID(w, cell(w, at)) end
function lotl.voxelName(id) local im = lotl.items(); return im and lotl.itemName(im:GetVoxelIDToItemID(id)) or nil end
-- digs a hole. 100 is one metre. Returns how many voxels it removed.
function lotl.dig(at, radius)
    local t, w = vt(); local got = t:VoxelHit(w, at, { X = 0, Y = 0, Z = 1 }, math.max(10, math.min(radius or 50, 400)) + 0.0, false, {}, {}); local n = 0
    for _, v in pairs(got or {}) do n = n + (type(v) == "userdata" and v:get() or tonumber(v) or 0) end
    return n
end
-- drops something that flows or burns: "acid", "oil", "gas", "snow" or "fire". Size is in voxels, 1 to 10.
function lotl.pour(what, at, size)
    local t, w = vt(); local n = math.max(1, math.min(math.floor(size or 3), 10))
    if what == "acid" then t:AddAcidBlob(w, at, n) elseif what == "oil" then t:AddOilBlob(w, at) elseif what == "gas" then t:AddGasBlob(w, at, n)
    elseif what == "snow" then t:AddSnowBlob(w, at, n) elseif what == "fire" then t:AddFireVoxel(w, cell(w, at), true)
    else error('lotl.pour knows "acid", "oil", "gas", "snow" and "fire", not "' .. tostring(what) .. '"', 2) end
end

---------------------------------------------------------------- changed values (made with the Mod Kit's editor)
-- tweaks.lua holds the changes. They are applied when a world loads, follow the file while the game runs,
-- and go back to the game's own values when the mod is turned off. Nothing in the game's files is changed.
local function same(a, b)
    if type(a) ~= type(b) then return false end
    if type(a) == "number" then return a == b or math.abs(a - b) <= 1e-5 * math.max(1, math.abs(a), math.abs(b)) end
    if type(a) ~= "table" then return a == b end
    for k, v in pairs(a) do if not same(v, b[k]) then return false end end
    for k in pairs(b) do if a[k] == nil then return false end end
    return true
end
local function getIngredients(r)
    local t, list = {}, r.Ingredients
    for i = 1, #list do local g, ids = list[i], {}; g.ItemIDs:ForEach(function(e) ids[#ids + 1] = e:get() end); table.sort(ids); t[i] = { items = ids, n = g.Amount, use = g.ConsumeItem } end
    return t
end
local function setIngredients(r, want)
    local list = r.Ingredients
    if #list > #want then list:Empty() end                                  -- a list can grow by one at a time, but only shrink to nothing
    for i, w in ipairs(want) do
        local g = list[i]; g.ItemIDs:Empty(); for _, id in ipairs(w.items) do g.ItemIDs:Add(id) end
        g.Amount, g.ConsumeItem = w.n, w.use ~= false
    end
end
local function getDrop(t, id)
    if not t.Items:Contains(id) then return false end
    local e = t.Items:Find(id):get(); return { chance = e.Chance, min = e.AmountRange.LowerBound.Value, max = e.AmountRange.UpperBound.Value }
end
local function setDrop(t, id, w)
    if not w then if t.Items:Contains(id) then t.Items:Remove(id) end; return end
    if t.Items:Contains(id) then
        local e = t.Items:Find(id):get(); e.Chance = w.chance; local a = e.AmountRange
        a.LowerBound.Type, a.LowerBound.Value, a.UpperBound.Type, a.UpperBound.Value = 1, w.min, 1, w.max
    else t.Items:Add(id, { Chance = w.chance, AmountRange = { LowerBound = { Type = 1, Value = w.min }, UpperBound = { Type = 1, Value = w.max } } }) end
end
local LIST = { item = "ItemDataAssets", recipe = "Recipes", spell = "MagicSpellDataAssets" }
local function resolve(gm, t)                                               -- the object a change is about, looked up fresh every time
    if t.kind == "world" then return gm and ok(gm.AIManager) and gm.AIManager or nil end
    local o = static(t.path); if o then return o end
    if LIST[t.kind] and gm then                                             -- a game update may have moved it: look for its name
        local list = gm.ItemManager[LIST[t.kind]]
        for i = 1, #list do if ok(list[i]) and list[i]:GetFName():ToString() == t.key then return list[i] end end
    end
end
local undo, applied, recipesChanged = {}, 0, false
local function put(t, o, field, value)
    local old = o[field]
    if type(old) ~= type(value) then error("this version of the game has no value called " .. field) end
    if same(old, value) then return false end
    o[field] = value; undo[#undo + 1] = { t = t, field = field, old = old, new = value }; return true
end
local function reindex(gm) local im = gm.ItemManager; im.ProducedItemIDToRecipes:Empty(); im.IngredientItemIDToRecipes:Empty(); im:Init() end
local function refresh(p) p:UpdateMaxHealth(); p:UpdateMaxMana(); p:UpdateMaxStamina(); p:UpdateWalkSpeed() end
local function restore(gm)                                                  -- back to the game's own values, unless something else changed them since
    for i = #undo, 1, -1 do
        local u = undo[i]
        try("putting back a value", function()
            local o = resolve(gm, u.t); if not o then return end
            if u.ingredients then if same(getIngredients(o), u.new) then setIngredients(o, u.ingredients) end
            elseif u.drop then if same(getDrop(o, u.drop), u.new) then setDrop(o, u.drop, u.old) end
            elseif same(o[u.field], u.new) then
                o[u.field] = u.old
                if u.t.kind == "player" then for _, p in ipairs(lotl.players()) do if same(p[u.field], u.new) then p[u.field] = u.old; refresh(p) end end end
            end
        end)
    end
    undo, applied = {}, 0
    if recipesChanged and gm then try("updating the recipe list", reindex, gm) end; recipesChanged = false
end
local ALSO = { BaseMaxHealth = { "MaxHealth", "Health" } }                  -- creatures start with these, so they have to match
local function apply(gm, t)
    local o = resolve(gm, t); if not o then error("not found in this version of the game") end
    for k, v in pairs(t.set or {}) do
        put(t, o, k, v); if k == "ProducedItem" then recipesChanged = true end
        for _, also in ipairs(t.kind == "creature" and ALSO[k] or {}) do put(t, o, also, v) end
    end
    if t.ingredients then
        for _, g in ipairs(t.ingredients) do table.sort(g.items); g.use = g.use ~= false end
        local old = getIngredients(o)
        if not same(old, t.ingredients) then
            setIngredients(o, t.ingredients); recipesChanged = true
            undo[#undo + 1] = { t = t, ingredients = old, new = getIngredients(o) }
        end
    end
    for id, w in pairs(t.drops or {}) do
        local old = getDrop(o, id)
        if not same(old, w) then setDrop(o, id, w); undo[#undo + 1] = { t = t, drop = id, old = old, new = getDrop(o, id) } end
    end
end
local function applyPlayers(list)                                           -- the players that are here now; new ones start with the values set above
    for _, t in ipairs(list) do if t.kind == "player" then
        for _, p in ipairs(lotl.players()) do
            local changed = false
            for k, v in pairs(t.set or {}) do if type(p[k]) == type(v) and not same(p[k], v) then p[k] = v; changed = true end end
            if changed then refresh(p) end
        end
    end end
end
local function applyAll(gm, list)
    local bad = {}
    for _, t in ipairs(list) do
        local good, e = pcall(apply, gm, t)
        if good then applied = applied + 1 else bad[#bad + 1] = (t.label or t.key or t.kind) .. ": " .. tostring(e):gsub("^.-:%d+: ", "") end
    end
    if recipesChanged then try("updating the recipe list", reindex, gm) end
    return bad
end
local function read(path) local f = io.open(path, "rb"); if not f then return nil end; local d = f:read("a"); f:close(); return d end
local function report(bad, note)
    local f = io.open(DIR .. "tweaks_state.txt", "wb"); if not f then return end
    f:write(string.format("%d\n%s\n", applied, note or ""), table.concat(bad or {}, "\n")); f:close()
end
function lotl.useTweaks()
    local file, text, list, gmAt, meAt = DIR .. "Scripts/tweaks.lua", nil, {}, 0, nil
    local function check()
        local new = read(DIR .. "enabled.txt") and read(file) or ""         -- turned off in the Mod Kit: back to the game's own values
        if ModRef and ModRef:GetSharedVariable("lotl_hold") == true then new = "" end   -- the helper is reading the game's own values right now
        local gm = lotl.game(); if gm and not lotl.items() then gm = nil end
        local g = gm and gm:GetAddress() or 0
        if new ~= text then
            local data = {}
            if new ~= "" then
                local fn, e = load(new, "=tweaks.lua", "t", {}); local good, r = pcall(fn or error, e)
                if not good or type(r) ~= "table" then text = new; lotl.log("ERROR: tweaks.lua can't be read: " .. tostring(r)); return report({ "tweaks.lua can't be read: " .. tostring(r) }) end
                data = r
            end
            restore(gm); text, list, gmAt, meAt = new, data, 0, nil
        end
        if g == 0 then
            if gmAt ~= -1 then gmAt = -1; report({}, "waiting for a world") end
            return
        end
        if g ~= gmAt then
            restore(gm); gmAt, meAt = g, nil                                -- some values outlive a world, so start from the game's own
            local bad = applyAll(gm, list); report(bad)
            if #list > 0 then lotl.log(applied .. " of " .. #list .. " changes applied" .. (#bad > 0 and ". Problems: " .. table.concat(bad, "; ") or "")) end
        end
        local here = {}; for _, p in ipairs(lotl.players()) do here[#here + 1] = string.format("%x", p:GetAddress()) end
        here = table.concat(here, " "); if here ~= meAt then meAt = here; applyPlayers(list) end
    end
    every(1000, function() try("changed values", check) end)
end

return lotl
