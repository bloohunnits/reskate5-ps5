-- ReSkate 5: the output resolution, picked in the menu and used from the next start.
-- The app's start program writes "using" (what this run was started with) before the game opens
-- and reads "resolution" at the next start (title/pc5_reskate_size.h).
local KEYS = {"1080p", "1440p", "2160p"}
local NAMES = {"1080p", "1440p", "4K"}

local function name_of(key)
    for i, known in KEYS do if known == key then return NAMES[i], i end end
    return if type(key) == "string" then key else "unknown", 0
end

local using = reskate.storage.get("using")
local picked = reskate.storage.get("resolution")
if type(picked) ~= "string" then picked = using end

reskate.menu.page("ReSkate 5", function(ui)
    local name, lit = name_of(picked)
    ui:card("OUTPUT RESOLUTION", "Now " .. name_of(using))
    local choice = ui:buttons("resolution", NAMES, lit)
    if choice and KEYS[choice] and KEYS[choice] ~= picked then
        picked = KEYS[choice]
        reskate.storage.set("resolution", picked)
        name = NAMES[choice]
    end
    if picked ~= using then
        ui:warn(name .. " is saved. Wait a few seconds, then close ReSkate 5 and start it again to use it.")
    else
        ui:note("A change is used the next time you start ReSkate 5.")
    end
    ui:note("For 4K, set FSR to Balanced in the game's graphics settings. For 1080p and 1440p, Native is the sharpest.")
end)
