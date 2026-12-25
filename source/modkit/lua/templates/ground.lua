-- {{NAME}}: press a key to dig a big hole where you look. With SHIFT it pours snow instead.
local lotl = require("lotl")

local RADIUS = 150      -- 100 is one metre, 400 is the most
local SNOW = 6          -- size of the snow blob, 1 to 10

lotl.key("{{KEY}}", function(player)
    local at = lotl.look(player)
    if not at then lotl.message("Look at the ground closer to you", player); return end
    local n = lotl.dig(at, RADIUS)
    lotl.log("dug " .. n .. " voxels")
end)

lotl.key("SHIFT+{{KEY}}", function(player)
    local at = lotl.look(player)
    if at then lotl.pour("snow", at, SNOW) end
end)
