-- {{NAME}}: press a key to switch between day and night. With SHIFT, time stops or goes on.
local lotl = require("lotl")

local stopped = false

lotl.key("{{KEY}}", function(player)
    local now = lotl.time()
    local isDay = now > 600 and now < 1800
    lotl.setTime(isDay and 2300 or 900)
    lotl.message(isDay and "Good night" or "Good morning", player)
end)

lotl.key("SHIFT+{{KEY}}", function(player)
    stopped = not stopped
    lotl.stopTime(stopped)
    lotl.message(stopped and "Time stands still" or "Time goes on", player)
end)
