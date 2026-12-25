-- {{NAME}}: gives you items the first time you enter a world.
local lotl = require("lotl")

local ITEMS = {
    { "Copper Sword", 1 },
    { "Torch", 5 },
    { "Rope", 2 },
}

-- Remembers which worlds already got their items.
local FILE = lotl.folder .. "worlds_done.txt"
local function isDone(world)
    local f = io.open(FILE, "r"); if not f then return false end
    for line in f:lines() do if line == world then f:close(); return true end end
    f:close(); return false
end

lotl.onWorld(function(player)
    local world = lotl.worldName()
    if not world or isDone(world) then return end
    for _, it in ipairs(ITEMS) do lotl.give(it[1], it[2], player) end
    local f = io.open(FILE, "a"); if f then f:write(world, "\n"); f:close() end
    lotl.message("Here is your starter kit", player)
end)
