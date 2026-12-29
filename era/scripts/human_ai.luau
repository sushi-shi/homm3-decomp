--!strict
--@setting 3
--@option always
-- Bit 0 preserves custom scenarios. Bit 1 replaces weak starting heroes.
local api = require("./api")
local heroes = require("./ai_heroes")
local settings = require("./ai_settings")
local distance = require("./ai_sight").distance
local conf = settings.values

local function sight(e:api.Scenario,r:api.ScenarioResult)
    settings.load(e)
    distance(r, conf.radius)
end
local function plan(e:api.AIPlan,r:api.AIPlanResult)
    local advanced=e.generated or not conf.lite
    r.equipment=settings.dresses(e.generated)
    if advanced and conf.troops and api.profile.ai_troops~=nil then
        r.troops=true
        r.open=conf.visible
        r.upgrades=conf.upgrades
    end
    r.reserve=conf.lowTier
    if api.profile.ai_handicaps~=nil then r.mana=conf.mana end
end
local function order(candidates: api.TurnCandidates, ranking: api.TurnRanking)
    local rows: {api.TurnRank} = {}
    for i = 0, candidates.count - 1 do
        table.insert(rows, {slot=i, value=heroes.score(candidates.heroes[i])})
    end
    -- OW:H walks by hero ID. Inserting a tie before its predecessor
    -- gives the later hero priority.
    table.sort(rows, function(a: api.TurnRank, b: api.TurnRank)
        if a.value == b.value then return a.slot > b.slot end
        return a.value > b.value
    end)
    ranking.write, ranking.count = true, #rows
    for pos, entry in rows do
        local row = ranking.heroes[pos - 1]
        row.slot, row.value = entry.slot, entry.value
    end
end

-- Settle every starting roster before the Difficulty Mod grants opening
-- armies, including the computers that have yet to take their first turn.
local function founder(e: api.TurnActor, r: api.TurnActorResult)
    local f = e.founders
    if not f.active or f.tyrant or heroes.specialty(f.current.ability,f.current.subject) >= 100 then return end
    for i=0,f.count-1 do
        local c = f.choices[i]
        if heroes.specialty(c.ability,c.subject) >= 100 then
            r.action, r.successor = "replace", i
            return
        end
    end
end

local single = settings.single
local function morning(e: api.Turn, r: api.TurnResult)
    if e.phase == "starting" and e.first and e.day == 1 and conf.replaceHeroes
        and (e.generated or not conf.lite) then
        r.walk, r.actors.scope, r.actors.count = "actors", "computers", 1
        return
    end
    if e.phase ~= "begin" or not settings.active(e) then return end
    if e.players[e.player].tyrant then
        if e.subject == "summary" then r.ranking.write = true end
        return
    end
    if e.subject == "summary" then
        r.walk = "ranking"
        return
    elseif e.subject == "ranking" then
        order(e.candidates, r.ranking)
        return
    end
    if e.subject ~= "hero" or api.profile.ai_handicaps == nil or conf.experience <= 0 then return end
    -- Handicaps.erm 80-85 gives the new total with single precision.
    local xp = e.hero.experience
    if xp <= 0 or e.hero.level >= 70 then return end
    local multiplier = single(single(conf.experience / 100) + 1)
    local total = single(single(xp) * multiplier)
    if total < 2147483648 then r.hero.experience = math.max(0, math.floor(total) - xp) end
end

return {onScenario=sight,onAIPlan=plan,onTurn=api.at(1599, morning),
    onTurnActor=api.at(1599, founder)}
