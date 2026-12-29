--!strict
local E = require("../api/events")
local State = require("../api/state")
local lastHire = State.record().counter()
local G = require("../api/game")
local C = require("../api/catalog")

local skill, unit = C.skill, C.creature
local secondary, creature, resource, magic, universal, speed, other = 0, 1, 2, 3, 4, 5, 8
local chainLightning, meteorShower, stoneSkin, haste = 19, 23, 46, 53

local function computer(e: E.Turn): boolean
    return e.player >= 0 and e.wallet.player == e.player
        and e.players[e.player].alive and not e.players[e.player].human
end

-- Several independent options need the same ordered roster. The first
-- enabled member requests it once, before the separate tavern pass.
local ranked = {
    "strategy", "rival_loadouts", "rival_recovery", "supply_lines",
    "sponsored_upgrades", "tavern_draft", "sponsored_draft",
}
local drafts = {"tavern_draft", "sponsored_draft"}
local supplies = {"supply_lines", "sponsored_upgrades"}

local function firstEnabled(features: {string}): boolean
    for _, feature in ipairs(features) do
        if G.enabled(feature) then return G.feature() == feature end
    end
    return false
end

local function specialty(kind: number, subject: number): number
    if kind == secondary then
        if subject == skill.navigation or subject == skill.mysticism or subject == skill.eagleEye
            or subject == skill.estates or subject == skill.artillery or subject == skill.intelligence then
            return 30
        elseif subject == skill.logistics or subject == skill.armorer or subject == skill.offence
            or subject == skill.resistance or subject == skill.necromancy then
            return 120
        end
    elseif kind == creature or kind == universal then
        if subject == unit.ballista or subject == unit.troglodyte or subject == unit.imp
            or subject == unit.gnoll or subject == unit.dwarf or subject == unit.walkingDead
            or subject == unit.goblin then
            return if kind == creature then 35 else 65
        elseif subject == unit.demon or subject == unit.skeleton then
            return if kind == creature then 120 else 150
        end
        if kind == universal and G.enabled("specialization") then return 115 end
    elseif kind == resource then
        return 25
    elseif kind == magic then
        if not G.enabled("remagic") and (subject == chainLightning or subject == haste
            or subject == meteorShower or subject == stoneSkin) then return 35 end
        return 65
    elseif kind == speed and subject == 2 then
        return 150
    elseif kind == other and subject == 1 then
        return 35
    end
    return 100
end

-- Compare both active heroes and tavern offers without equipment. Carry
-- the specialty weights in hundredths until all stats are counted.
local function score(h: E.TurnCandidate): number
    local p = h.primary
    local points = h.level * 6 * specialty(h.ability, h.subject)
        + (p[0] + p[1]) * 150 + (p[2] + p[3]) * 100 - math.max(0, p[3] - 18) * 50
    return math.clamp(points, 0, 2147483647)
end

type Entry = {slot: number, id: number, value: number}

local function better(a: Entry, b: Entry): boolean
    if a.value ~= b.value then return a.value > b.value end
    return a.id < b.id
end

local function ranking(e: E.Turn, r: E.TurnResult)
    if not firstEnabled(ranked) then return end
    if e.phase == "starting" and e.first and e.day == 1 and e.generated and G.enabled("strategy") then
        r.walk = "actors"
        r.actors.scope = "computers"
        r.actors.count = 1
        return
    end
    if e.phase ~= "begin" or not computer(e) then return end
    if e.subject == "summary" then
        if e.players[e.player].tyrant then r.ranking.write = true else r.walk = "ranking" end
    elseif e.subject == "ranking" then
        local order: {Entry} = {}
        for i = 0, e.candidates.count - 1 do
            local hero = e.candidates.heroes[i]
            table.insert(order, {slot = i, id = hero.id, value = score(hero)})
        end
        table.sort(order, better)
        r.ranking.write = true
        r.ranking.count = #order
        for i, entry in ipairs(order) do
            local row = r.ranking.heroes[i - 1]
            row.slot = entry.slot
            row.value = entry.value
        end
    end
end

local function founder(e: E.TurnActor, r: E.TurnActorResult)
    local f = e.founders
    if not f.active or f.tyrant or specialty(f.current.ability, f.current.subject) >= 100 then return end
    local best = 99
    for i = 0, f.count - 1 do
        local candidate = f.choices[i]
        local value = specialty(candidate.ability, candidate.subject)
        if value > best then
            best = value
            r.action = "replace"
            r.successor = i
        end
    end
end

local function plan(e: E.AIPlan, r: E.AIPlanResult)
    if not firstEnabled(ranked) then return end
    if e.activity == "passage" then
        r.halt = G.enabled("rival_recovery") and e.crossings >= 4
        return
    end
    r.equipment = G.enabled("rival_loadouts")
    r.share = r.equipment and e.activity == "morning"
    r.assemble = r.equipment and (e.activity == "morning" or e.activity == "evening")
    r.leadersFirst = e.activity == "evening"
    r.troops = G.enabled("supply_lines") or G.enabled("sponsored_upgrades")
    if e.activity == "town" then
        -- Keep a threatened town's garrison for another week.
        r.troops = r.troops and e.rank >= 1 and e.rank <= 2
        r.open = r.troops and not e.danger and (e.lastThreat == 0 or e.day - e.lastThreat > 7)
        r.clearThreat = r.open
    end
    r.upgrades = if r.troops then 1 else 0
    r.reserve = 2
    r.mana = if G.enabled("evening_refill") then 1 elseif G.enabled("rival_handicaps") then 2 else 0
end

local function consolidate(e: E.AILink, r: E.AILinkResult)
    if not firstEnabled(supplies) then return end
    if e.unit == e.target then
        r.join = true
    elseif e.target >= 0 and e.upgrades ~= 0 and (e.target == e.base or e.target == e.upgrade) then
        r.join = true
        r.improve = e.target == e.base
        r.pay = not G.enabled("sponsored_upgrades")
    end
end

local function draft(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "begin" or e.subject ~= "summary" or not computer(e) or e.day <= 1
        or lastHire.get(e.memory) == e.day or not e.mapOpen or e.players[e.player].tyrant then return end
    if firstEnabled(drafts) then r.walk = "tavern" end
end

local function recruit(e: E.TavernOrder, r: E.TavernOrderResult)
    if not firstEnabled(drafts) then return end
    if e.stage == "gate" then
        r.visit = e.owner == e.player and e.visitor < 0 and e.tavern
        if r.visit then r.preference = e.dwellings + (if e.danger then 0 else 16) end
        return
    end
    if e.stage ~= "offers" or e.town < 0 or e.limit <= 0 then return end
    local sponsored = G.feature() == "sponsored_draft"
    if not sponsored and (e.cost < 0 or e.gold < e.cost) then return end
    local choice, value = -1, -1
    for i = 0, #e.offers - 1 do
        local offer = e.offers[i]
        if offer.id < 0 then continue end
        local points = score(offer)
        if points > value then
            value = points
            choice = i
        end
    end
    if choice < 0 then return end
    if e.mobile >= math.min(e.capacity, e.limit, 2 + e.difficulty) or e.count >= #e.ranked then
        -- Only a mobile hero frees a field slot. Never retire a named
        -- scenario character to make room for a stronger candidate.
        if not e.generated then return end
        local last = e.count - 1
        while last >= 0 and not e.ranked[last].mobile do last -= 1 end
        if last < 0 or value <= e.ranked[last].value then return end
        r.drop = last
        r.release = true
    end
    r.hire = true
    if sponsored then r.price = 0 end
    lastHire.set(r.memory, e.day)
    r.slot = choice
    r.value = value
    local position = r.insert
    while position < e.count and value <= e.ranked[position].value do position += 1 end
    r.insert = position
end

return table.freeze({
    computer = computer, firstEnabled = firstEnabled,
    ranking = ranking, founder = founder, plan = plan, consolidate = consolidate,
    draft = draft, recruit = recruit,
})
