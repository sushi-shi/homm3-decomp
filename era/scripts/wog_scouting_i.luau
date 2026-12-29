--!strict
--@script 75
--@option 215
-- WoG 215. Human players can suspend daily Rogue recruitment by hero.
local api = require("./api")
local say = require("./text_wog_75").say
local ids = require("./ids")
local changes = require("./changes")
local scout = ids.skill.scouting
local speculum,spyglass = 52,53

local function morning(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "begin" or e.day <= 1 or e.player < 0 or not changes.heroes(e, r) then return end
    local h = e.hero
    local rank = h.skills[scout]
    if rank == 0 or (e.memory[0] ~= 0 and e.players[e.player].human and not e.solo) then return end

    local recruits = 2 * rank - 1
    for slot = 0, 18 do
        local item = h.inventory.body[slot]
        if item == speculum or item == spyglass then recruits += 1 end
    end
    r.join.count = 1
    r.join.units[0], r.join.amounts[0] = ids.creature.rogue, recruits
end

-- Option 58 owns the left click even at setting 0. With only 215, use
-- the ordinary left click. The meeting screen keeps its normal help.
local function ask(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.view ~= "hero" or e.control ~= "skill" or e.part ~= "icon" or not e.down
        or e.skill ~= scout or e.mastery == 0 or e.held >= 0 or e.owner < 0 or e.owner ~= e.viewer
        or e.right ~= (api.profile.wog_espionage ~= nil) then return end
    if e.phase == "start" then
        local on, off = say(103035), say(103036)
        r.action = "confirm"
        r.prompt = say(103036 + math.min(e.mastery, 3), {
            Z2 = e.description, ["Z-1"] = if e.disabled then off else on,
            ["Z-2"] = if e.disabled then on else off,
        })
    elseif e.phase == "accept" then
        r.action = "preference"
    else
        return
    end
    r.disable = not e.disabled
end

local function describe(e: api.Description,r: api.DescriptionResult)
    if e.kind~="artifact" then return end
    if e.id==speculum then r.text = say(103024)
    elseif e.id==spyglass then r.text = say(103025) end
end

return {
    onTurn = api.at(3000, morning),
    onHeroCommand = api.at(350, ask),
    onDescription = describe,
}
