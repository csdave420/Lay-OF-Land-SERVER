-- {{NAME}}: press a key to get items.
local lotl = require("lotl")

-- Change this list. Names are the ones you see in the game.
local ITEMS = {
    { "Torch", 10 },
    { "Rope", 5 },
}

lotl.key("{{KEY}}", function(player)
    for _, it in ipairs(ITEMS) do
        local got = lotl.give(it[1], it[2], player)
        if got < it[2] then lotl.message("Your inventory is full", player); return end
    end
end)
