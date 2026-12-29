--!strict
--@option 793
-- ERA Scripts 793
local api = require("./api")
local skill = require("./ids").skill.estates
local say = require("./text_es793").say

local function setup(_e: api.Scenario, r: api.ScenarioResult)
    r.townEstates = true
end

local economy = require("./economy")

local function income(e: api.TownIncome, r: api.TownIncomeResult)
    local before = r.total
    local other = math.max(0, e.estates - e.focused)
    economy.income(r, economy.share(before, e.estates, 20))
    if e.focused > 0 then
        local without = math.min(2147483647, before + economy.share(before, other, 20))
        r.contribution += r.total - without
    end
end

local function hint(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.control ~= "skill" or e.skill ~= skill or e.mastery == 0 or e.held >= 0
        or e.phase ~= "start" or not e.down or e.owner < 0 or e.viewer ~= e.owner
        or (e.view ~= "hero" and e.view ~= "meeting") then return end
    local estates = api.profile.wog_estates_i ~= nil or api.profile.wog_estates_ii ~= nil
    if estates and e.part == "icon" then return end
    r.action = "notice"
    r.prompt = say("es.793.desc" .. math.min(3, e.mastery)) ..
        say("es.793.currBonus", {gold = e.estatesBonus})
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill then
        local first = say(if e.rank == 0 then "es.793.name" else "es.793.desc" .. e.rank)
        local tail = string.match(r.text, "\n(.*)$")
        r.text = if e.rank > 0 and tail then first .. "\n" .. tail else first
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == skill then
        r.text = say("es.793.spec")
    end
end

return { onScenario = setup, onTownIncome = api.at(200, income), onHeroCommand = hint, onDescription = describe }
