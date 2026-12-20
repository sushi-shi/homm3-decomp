--!strict
-- ERA Scripts 783. Only human visits pay. AI keeps the game's fallback.
local api = require("./api")
local skill = require("./ids").skill
local english = require("./english")
local text = english.es783
local format = require("./messages").format
local wisdom = {text.spell1, text.spell2, text.spell3}

local function convert(e: api.Obelisk, r: api.ObeliskResult)
    r.lesson = if e.land and e.roll == 4 + skill.navigation then 4 + skill.logistics else e.roll
end

local function teach(e: api.Scholar, r: api.ScholarResult)
    local price = 250
    local problem = ""
    if e.kind == "secondary" then
        price = 500 * (e.mastery + 1)
        if e.mastery == 3 or (e.mastery == 0 and e.full) then problem = text.noNew end
    elseif e.kind == "spell" then
        price = e.level * e.level * 200
        if not e.book then problem = text.spell0 end
        if e.wisdom < e.level - 2 then problem = wisdom[e.level - 2] end
        if e.known then problem = text.noNew end
    end
    r.price = price * (100 - e.discount) // 100
    if problem == "" and e.gold < r.price then problem = text.cantAfford end
    r.learn = problem == ""
    local condition = format(if r.learn then text.ask else problem, {gold=r.price})
    r.prompt = format(text.dlg, {spec=e.name, condition=condition})
    r.hint = text.rmb .. " " .. e.name
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill.diplomacy and e.rank > 0 and string.find(r.text, "surrender price") then
        r.text ..= "\n" .. format(english.es786.scholar, {percent=e.rank * 10})
    end
end
return { onObelisk = convert, onScholar = teach, onDescription = describe }
