-- LOTL Mod Kit helper: connects the Mod Kit to the running game.
-- It runs what you try on the Mod Kit's "Live game" page, reloads mods, and reads the item list from your game.
-- It only talks to the Mod Kit through files in its own "io" folder. Delete this mod folder to remove it.
local lotl = require("lotl")
local VERSION = "1.0"
local IO = lotl.folder .. "io/"

local function read(path) local f = io.open(path, "rb"); if not f then return nil end; local d = f:read("a"); f:close(); return d end
local function write(path, d)                                               -- never leaves a half-written file for the Mod Kit to read
    local f = io.open(path .. ".tmp", "wb"); if not f then return end
    f:write(d); f:close(); os.remove(path); os.rename(path .. ".tmp", path)
end
local function take(path) local d = read(path); if d then os.remove(path) end; return d end

---------------------------------------------------------------- running what was typed in the Mod Kit
local function show(v, depth)
    local t = type(v)
    if t == "string" then return depth and string.format("%q", v) or v end
    if t == "table" then
        if (depth or 0) > 2 then return "{...}" end
        local out, n = {}, 0
        for k, x in pairs(v) do n = n + 1; if n > 40 then out[#out + 1] = "..."; break end; out[#out + 1] = (type(k) == "number" and "" or tostring(k) .. " = ") .. show(x, (depth or 0) + 1) end
        return "{ " .. table.concat(out, ", ") .. " }"
    end
    if t == "userdata" then
        for _, m in ipairs({ "GetFullName", "ToString" }) do local good, s = pcall(function() return v[m](v) end); if good and type(s) == "string" then return s end end
        local good, x = pcall(function() return v:get() end); if good and x ~= v then return show(x, (depth or 0) + 1) end
        local size, n = pcall(function() return #v end); if size then return "list with " .. n .. " entries" end
    end
    return tostring(v)
end
local function run(text)
    local id, code = text:match("^%-%- (%w+)\r?\n(.*)$"); if not id then return end
    local out, good = {}, true
    local function say(...) local t = table.pack(...); for i = 1, t.n do t[i] = show(t[i]) end; out[#out + 1] = table.concat(t, "  ") end
    local env = setmetatable({ lotl = lotl, print = say, player = lotl.player(), game = lotl.game() }, { __index = _G })
    local fn, e = load("return " .. code, "=live", "t", env)
    if not fn then fn, e = load(code, "=live", "t", env) end
    if not fn then good = false; say((tostring(e):gsub("^live:", "line ")))
    else
        local r = table.pack(pcall(fn)); good = r[1]
        if not good then say((tostring(r[2]):gsub("^live:", "line "))) elseif r.n > 1 then say(table.unpack(r, 2, r.n)) end
    end
    write(IO .. "out_" .. id .. ".txt", (good and "ok\n" or "error\n") .. table.concat(out, "\n"))
end

---------------------------------------------------------------- the item list, read from the running game
local function json(v)
    local t = type(v)
    if t == "string" then return '"' .. v:gsub('[%c"\\]', function(c) return string.format("\\u%04x", c:byte()) end) .. '"' end
    if t == "number" then if v ~= v or v == math.huge or v == -math.huge then return "0" end; return math.type(v) == "integer" and tostring(v) or string.format("%.7g", v) end
    if t == "table" then
        local o = {}
        if v[1] ~= nil or next(v) == nil then for i, x in ipairs(v) do o[i] = json(x) end; return "[" .. table.concat(o, ",") .. "]" end
        for k, x in pairs(v) do o[#o + 1] = json(tostring(k)) .. ":" .. json(x) end; return "{" .. table.concat(o, ",") .. "}"
    end
    return tostring(v)
end
local function path(o) return o:GetFullName():match("^%S+%s+(.+)$") or "" end
local function key(o) return o:GetFName():ToString() end
local function values(o, fields) local r = {}; for _, k in ipairs(fields or {}) do local v = o[k]; if type(v) == "number" or type(v) == "boolean" then r[k] = v end end; return next(r) and r or nil end
local function catalog(req)
    local gm, im = lotl.game(), lotl.items(); local c = { build = req.build, items = {}, recipes = {}, spells = {}, creatures = {}, loot = {} }; local tables = {}
    local list = im.ItemDataAssets
    for i = 1, #list do local o = list[i]; if lotl.valid(o) then
        local cls = o:GetClass():GetFName():ToString()
        c.items[#c.items + 1] = { id = i - 1, key = key(o), path = path(o), cls = cls, name = o.ItemName:ToString(), cat = o.CreativeInventoryCategory, f = values(o, req.classes[cls] or req.classes.Item) }
    end end
    list = im.Recipes
    for i = 1, #list do local o = list[i]; if lotl.valid(o) then
        local cls, ing, st = o:GetClass():GetFName():ToString(), {}, {}; local g = o.Ingredients
        for k = 1, #g do local e, ids = g[k], {}; e.ItemIDs:ForEach(function(x) ids[#ids + 1] = x:get() end); ing[k] = { items = ids, n = e.Amount, use = e.ConsumeItem } end
        if cls == "PlaceableRecipe" then o.ValidUseables:ForEach(function(x) st[#st + 1] = x:get() end) end
        c.recipes[#c.recipes + 1] = { id = i - 1, key = key(o), path = path(o), cls = cls, cat = o.Category, stations = st, ing = ing, f = values(o, req.classes[cls]) }
    end end
    list = im.MagicSpellDataAssets
    for i = 1, #list do local o = list[i]; if lotl.valid(o) then c.spells[#c.spells + 1] = { id = i - 1, key = key(o), path = path(o), name = o.SpellName:ToString(), f = values(o, req.classes.SPELL) } end end
    local function loot(o, who)
        local p = path(o); local t = tables[p]
        if not t then
            t = { key = key(o), path = p, who = {}, items = {} }; tables[p] = t; c.loot[#c.loot + 1] = t
            o.Items:ForEach(function(k, v) local e = v:get(); t.items[#t.items + 1] = { item = k:get(), chance = e.Chance, min = e.AmountRange.LowerBound.Value, max = e.AmountRange.UpperBound.Value } end)
        end
        if who then t.who[#t.who + 1] = who end
    end
    gm.AIManager.AICharacterClasses:ForEach(function(k, v)
        local id, p = k:get():ToString(), path(v:get()):gsub("%.([^%.]+)$", ".Default__%1"); local o = StaticFindObject(p)
        if lotl.valid(o) then
            c.creatures[#c.creatures + 1] = { key = id, path = p, f = values(o, req.classes.CREATURE) }
            pcall(function() local l = o.DroppedItemsLootTable; if lotl.valid(l) then loot(l, id) end end)
        end
    end)
    list = im.LootTables; for i = 1, #list do if lotl.valid(list[i]) then loot(list[i]) end end
    local p = StaticFindObject(req.player); if lotl.valid(p) then c.player = { path = req.player, f = values(p, req.classes.PLAYER) } end
    c.world = { f = values(gm.AIManager, req.classes.WORLD) }
    return c
end

---------------------------------------------------------------- checking for work
local n, wanted = 0, nil
local function hold(on) if ModRef then ModRef:SetSharedVariable("lotl_hold", on) end end
hold(false)
local function tick()
    local cmd = take(IO .. "run.lua"); if cmd then run(cmd) end
    local again = take(IO .. "reload.txt")
    if again then local mod = again:match("^[%w_%-]+"); if mod and mod ~= lotl.name then lotl.log("reloading " .. mod); RestartMod(mod) end end
    n = n + 1; if n % 5 ~= 1 then return end                                -- the rest once a second
    if wanted then                                                          -- mods that change values have had time to put the game's own back
        local r = wanted; if n < r.at then return end; wanted = nil
        local good, e = pcall(function() write(IO .. "catalog.json", json(catalog(r))) end); hold(false)
        lotl.log(good and "item list sent to the Mod Kit" or "ERROR: the item list could not be read: " .. tostring(e))
    elseif lotl.items() then
        local req = take(IO .. "catalog_request.lua"); local fn = req and load(req, "=request", "t", {}); local r = fn and fn()
        if type(r) == "table" then r.at = n + 20; wanted = r; hold(true) end
    end
    write(IO .. "status.txt", string.format("version=%s\nplayers=%d\nworld=%s\nbeat=%d\n", VERSION, #lotl.players(), lotl.inWorld() and lotl.worldName() or "", n))
end
local busy = false
local function guarded() if busy then return end; busy = true; lotl.try("the Mod Kit helper", tick); busy = false end
os.remove(IO .. "run.lua"); os.remove(IO .. "reload.txt")                   -- left over from last time
if LoopInGameThreadWithDelay then LoopInGameThreadWithDelay(200, guarded) else LoopAsync(200, function() ExecuteInGameThread(guarded); return false end) end
lotl.log("helper " .. VERSION .. " ready")
