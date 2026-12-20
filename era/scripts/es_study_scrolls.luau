--!strict
-- ERA Scripts 880. Shift-click the mage guild to study scrolls in spell ID order.
local api = require("./api")
local text = require("./english").es880

local function study(e: api.Study, r: api.StudyResult)
    if e.phase == "open" then
        if not e.visiting then r.notice = text.noHero
        elseif not e.book then r.notice = text.noBook end
    elseif e.phase == "empty" then
        r.notice = text.noScroll
    elseif e.phase == "scroll" and not e.known and e.level <= e.guild then
        r.price = e.mana * e.mana * 5
        r.ask = string.gsub(text.ask, "@gold@", tostring(r.price))
        r.insufficient = text.cantAfford
    end
end

return { onStudy = study }
