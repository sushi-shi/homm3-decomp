--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local Site = require("../api/site")
local W = require("../api/world")
local Names = require("./landmark_sites")
local words = require("../api/text").market_of_time

local gold = C.resource.gold

type Lesson = {id: C.Skill, rank: C.Mastery, name: string}

-- Every learned skill. Warfare stands for the three war machine skills.
local function learned(hero: W.Hero): {Lesson}
    local shown: {[number]: boolean} = {}
    for _, id in ipairs(hero.skillOrder) do shown[id] = true end
    local warfare = G.enabled("warfare")
    local list: {Lesson} = {}
    for id = C.skill.pathfinding, C.skill.firstAid do
        local rank = hero:skill(id)
        local machine = warfare and Names.machine(id)
        if rank == 0 or (machine and not shown[id]) then continue end
        table.insert(list, {id = id, rank = rank, name = if machine then words.warfare() else G.name("skill", id)})
    end
    return list
end

local function visit(hero: W.Hero, _: W.Object, owner: W.Player): boolean
    if not owner.human then return false end
    local ui = W.ui
    local price = G.measure("cost", 0)
    local movement = G.measure("duration", 0)
    if hero.movement < movement or owner:resource(gold) < price then
        return Site.refuse(words.fee({gold = price, movement = movement}))
    end
    local list = learned(hero)
    if #list == 0 then return Site.refuse(words.noSkills()) end
    local rows: {string} = {}
    for _, one in ipairs(list) do table.insert(rows, one.name) end
    local row = ui:pick(words.pickSkill({gold = price, movement = movement}), rows)
    if not row then return true end
    local chosen = list[row]
    if not ui:ask(words.confirm({gold = price, movement = movement, skill = chosen.name}),
        {C.picture.secondarySkill, N.skillPicture(chosen.id, chosen.rank)}) then return true end
    if not hero:setSkill(chosen.id, C.mastery.none) then return true end
    owner:take(gold, price)
    hero.movement -= movement
    ui:refresh()
    return true
end

-- Wogification turns a tenth of three kinds of objects into markets, from
-- the first square of the map to the last.
local function place(_: E.MapPrepared, _: E.MapPreparedResult)
    if not (G.enabled("wogify") or G.enabled("wogify_light") or G.enabled("wogify_dense")) then return end
    local sites: {W.Object} = {}
    for _, kind in ipairs({C.object.defenseTower, C.object.rallyFlag, C.object.creatureBank}) do
        for _, one in ipairs(W.game:objects(kind)) do
            if one.kind ~= kind then continue end
            if kind ~= C.object.creatureBank or one.subtype == C.bank.griffin or one.subtype == C.bank.imp then
                table.insert(sites, one)
            end
        end
    end
    table.sort(sites, function(a: W.Object, b: W.Object): boolean return a.id < b.id end)
    for _, one in ipairs(sites) do
        if G.roll(1, 10) == 1 then one:replace(C.object.pyramid, C.landmark.market) end
    end
end

local site = Site.define("market_of_time", {{
    subtype = C.landmark.market, also = C.object.marketOfTime,
    name = words.name, hint = words.hint, visit = visit,
}})
return table.freeze({look = site.look, weigh = site.weigh, visit = site.visit, place = place})
