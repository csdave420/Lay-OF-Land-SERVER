-- {{NAME}}: press a key to make a creature appear in front of you.
local lotl = require("lotl")

local CREATURE = "Deer"     -- see "Game data" in the Mod Kit for all of them
local DISTANCE = 500        -- 100 is one metre

lotl.key("{{KEY}}", function(player)
    local c = lotl.spawn(CREATURE, lotl.inFront(DISTANCE, player))
    if not c then lotl.message("There is no room for it here", player) end
end)
