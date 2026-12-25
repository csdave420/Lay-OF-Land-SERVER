-- {{NAME}}
local lotl = require("lotl")

-- Runs each time a world has loaded.
lotl.onWorld(function(player)
    lotl.message("{{NAME}} is on")
end)

-- Runs when you press the key.
lotl.key("{{KEY}}", function(player)
    local at = lotl.position(player)
    lotl.message(string.format("You are at %.0f, %.0f, %.0f", at.X, at.Y, at.Z))
end)
