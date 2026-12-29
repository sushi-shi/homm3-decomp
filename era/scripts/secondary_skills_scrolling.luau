--!strict
--@option always
-- Secondary Skills Scrolling, lines 68-103. Hero pages use skill-number
-- order. Meetings and the kingdom overview keep the chosen slot order.
local skills = require("./hero_skills")
local api = require("./api")
local words = require("./text_buttons").say

local function show(e: api.HeroSheet, r: api.HeroSheetResult)
    if r.layout or (e.view ~= "hero" and e.view ~= "preview") then return end
    local learned = skills.learned(e.mastery, e.warfare)
    local pages = math.max(1, math.ceil(#learned / e.places))
    local page = if e.requested < 0 then pages - 1
        elseif e.requested < pages then e.requested else 0
    skills.layout(e, r, learned, page, pages)
end

-- Buttons.btn: both arrows are always there, beside the experience. The keys
-- are Page Up and Page Down.
local function buttons(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "hero" then return end
    for i, name in {"up", "down"} do
        local one = r.items[r.count]
        one.name = "sss_" .. name
        one.sprite = if i == 1 then "ScrollUp.def" else "ScrollDown.def"
        one.hint = words("sss.scroll_" .. name)
        one.help = one.hint
        one.x, one.y, one.width, one.height = 302, 229 + 48 * i, 12, 44
        one.key = if i == 1 then "pageUp" else "pageDown"
        r.count += 1
    end
end

-- Lines 13-28: without Shift, Ctrl or Alt.
local function press(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.view ~= "hero" or e.control ~= "button" or e.phase ~= "start" or e.down or e.right
        or e.shift or e.ctrl or e.alt or e.held >= 0 or e.owner < 0 or e.owner ~= e.viewer then return end
    if e.button == "sss_up" then r.action, r.page = "page", -1
    elseif e.button == "sss_down" then r.action, r.page = "page", 1 end
end

return { onHeroSheet = api.at(300, show), onScreenControls = buttons, onHeroCommand = api.at(500, press) }
