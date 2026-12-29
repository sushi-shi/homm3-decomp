--!strict
--@setting 0
--@script 53
--@option everywhere 185
-- WoG 185. Each player can switch off the messages of four scripts. The setting holds the first
-- choice, a bit for each row that is switched off. ERA_SystemOptionsExtension opens the window
-- from a button in the System Options (line 1242), so the right click of the map stays free.
local api = require("./api")
local say = require("./text_wog_53").say
local button = require("./text_buttons").say

local function defaults(_: api.MapOptions, r: api.MapOptionsResult, setting: number)
    r.messages = true
    r.muted = bit32.band(setting, 15)
end

local function menu(_: api.MessageMenu, r: api.MessageMenuResult)
    local on = api.profile
    if on.wog_sorcery ~= nil then r.rows[0] = say(125034) end
    if on.wog_cards_of_prophecy ~= nil then r.rows[1] = say(125037) end
    if on.wog_quick_combat ~= nil then r.rows[2] = say(125038) end
    if on.wog_bank ~= nil then r.rows[3] = say(125039) end
    for i = 0,3 do
        if r.rows[i] ~= "" then
            r.title = say(125033)
            return
        end
    end
    r.none = say(125040)
end

local function buttons(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "options" then return end
    local one = r.items[r.count]
    one.name, one.caption, one.help = "MessageDisabling", button("wog.185.buttonName"), button("wog.185.buttonHint")
    r.count += 1
end

local function press(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen == "options" and e.button == "MessageDisabling" and e.device == "left" and not e.down then
        r.action, r.panel = "panel", "messages"
    end
end

return { onMapOptions = defaults, onMessageMenu = menu, onScreenControls = buttons, onScreenCommand = press }
