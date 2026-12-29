--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("./quest_visit")
local F = require("./quest_field")

local chamber = V.sites.chamber
local words = T.death_chamber
local gold, mithril = C.resource.gold, C.resource.mithril
local creatures = C.creature
local kingSlot = F.sideSlots

local function name(e: E.Landmark, r: E.LandmarkResult)
    if e.id == chamber then r.name = words.name() end
end

local function found(e: E.SiteStart, r: E.SiteStartResult)
    if e.site == chamber then
        r.state[0] = G.roll(1, 4)
        r.guard = "set"
    end
end

-- While guarded the timer counts weeks of growth. Once cleared it counts
-- the days left to recover. The original strength stays in state[0].
local function day(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "day" or e.day <= 1 then return end
    if e.subject == "summary" then
        r.walk = "objects"
        r.objects.count = 1
        local row = r.objects.rows[0]
        row.kind = 63
        row.subtype = chamber
        row.exposedOnly = false
        row.together = false
    elseif e.subject == "object" and e.guard.kind == "chamber" then
        if e.guard.empty then
            r.guard.timer = math.max(0, e.guard.timer - 1)
            r.guard.action = if r.guard.timer > 0 then "timer" else "refill"
        elseif e.weekday == 1 then
            r.guard.timer = math.min(e.guard.timer, 95) + 1
            r.guard.action = "timer"
        end
    end
end

local function query(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local site = e.landmark
    if site.site ~= chamber then return end
    V.hint(e, r, if not site.seen then words.guarded()
        elseif not site.guarded then words.recovery({days = site.state[2]}) else words.gathered())
end

local function visit(e: E.Visit, r: E.VisitResult)
    if not V.claim(e, r, chamber) then return end
    if not e.human or not e.guarded then
        r.reply = "refuse"
        if not e.guarded then r.prompt = words.emptyChamber({days = e.state[2]}) end
        return
    end
    local strength = math.max(1, e.state[0]) + e.state[2]
    if e.phase == 0 then
        r.memo[0] = strength
        V.ask(r, 1, words.challenge({strength = strength}))
        V.picture(r.pictures[0], V.icon.unit, creatures.powerLich)
        return
    elseif e.memo[0] ~= strength then
        r.reply = "refuse"
        return
    elseif e.phase == 1 then
        if e.choice == 1 then V.fight(r, 2, creatures.powerLich, 1, strength) else r.reply = "cancel" end
        return
    end
    if e.phase ~= 2 or not e.victory then return end
    r.payment.change[gold] = V.credit(e, gold, G.measure("reward", 6000, {rank = strength}))
    if e.mithril then r.payment.change[mithril] = V.credit(e, mithril, 2 + 2 * strength) end
    r.joiner = if e.expanded then creatures.ghost else creatures.wraith
    r.joining = 10 * (strength + 1)
    r.closed = true
    r.state[1] = 1
    r.state[2] = G.measure("duration", 0, {low = 1, high = 1000000})
    V.picture(r.pictures[0], gold, r.payment.change[gold])
    V.picture(r.pictures[1], V.icon.unit, r.joining * 65536 + r.joiner)
    if e.mithril then V.picture(r.pictures[2], mithril, r.payment.change[mithril]) end
    r.prompt = words.victory()
end

local walls = {
    {id = 65, hexes = {59, 127, 89, 97}},
    {id = 34, hexes = {3, 5, 7, 9, 11, 13, 173, 175, 177, 179, 181, 183}},
    {id = 62, hexes = {21, 24, 26, 27, 30, 157, 160, 162, 163, 166}},
    {id = 61, hexes = {75, 79, 109, 113}},
}

local function deploy(e: E.BattleDeploy, r: E.BattleDeployResult)
    local strength = e.severity
    if e.site ~= chamber or strength <= 0 then return end
    if e.stage == "guards" then
        r.arrivals.radius = 5
        for i, hex in ipairs({41, 47, 143, 149}) do
            F.guard(r.arrivals.stacks[i - 1], creatures.dreadKnight, strength + 1, hex)
        end
        for i, hex in ipairs({6, 8, 10, 176, 178, 180}) do
            F.guard(r.arrivals.stacks[i + 3], creatures.wraith, 2 * strength + 1, hex)
        end
        F.guard(r.arrivals.stacks[10], creatures.lich, 10 * strength, 94)
    elseif e.stage == "arena" then
        r.setTerrain = true
        local arena = r.terrain
        arena.fog = true
        arena.noTactics = true
        local king = arena.champion
        king.unit = creatures.powerLich
        king.slot = kingSlot
        king.counters = 1
        king.hp = G.measure("health", 400, {rank = strength, low = 1, high = 1000000})
        king.speed = 50
        king.twice = true
        king.flying = strength >= 3
        king.melee = strength >= 3
        king.adjacent = strength >= 4
        king.freeAttack = strength >= 4
        king.fire = strength >= 6
        king.bonus = G.measure("power", 0, {rank = strength, high = 1000})
        local n = 0
        for _, wall in ipairs(walls) do
            for _, hex in ipairs(wall.hexes) do
                arena.walls[n].id = wall.id
                arena.walls[n].hex = hex
                n += 1
            end
        end
    end
end

local function reinforcements(e: E.BattleAction, plan: E.ScenePlan)
    if e.battle.round == 0 then
        local count = e.scene.severity + G.roll(1, 10)
        for i, hex in ipairs({60, 128, 90, 98}) do
            F.guard(plan.stacks[i - 1], creatures.lich, count, hex)
        end
    elseif e.battle.round == 1 then
        local count = G.measure("growth", 2, {rank = e.scene.severity, level = e.scene.level, low = 1, high = 1000000})
        local spirit = if e.scene.expanded then creatures.ghost else creatures.wraith
        for i, hex in ipairs({4, 12, 174, 182}) do
            F.guard(plan.stacks[i - 1], spirit, count, hex)
        end
    end
end

local curses = {52, 47, 45, 50}
local function battle(e: E.BattleAction, r: E.BattleActionResult)
    local court = e.scene
    if court.site ~= chamber or e.battle.placement or court.champion == 0 then return end
    local king = court.members[kingSlot]
    if king.generation ~= court.champion or king.unit ~= creatures.powerLich then return end

    local plan = r.scene
    if e.stage == "environment" then
        reinforcements(e, plan)
        return
    end
    if e.stage ~= "after" or e.order == "spell" or e.actor.count == 0 or e.actor.generation == 0
        or e.actor.slot < 0 or e.actor.side < 0 then return end
    local actor = e.actor.side * F.sideSlots + e.actor.slot
    local acted = court.members[actor]
    if acted.generation ~= e.actor.generation or acted.hex < 0 or acted.hex >= 187 then return end
    local strength = court.severity
    local n = 0
    plan.title = words.king()
    if actor == kingSlot then
        for i = 0, math.min(3, strength) - 1 do
            local power = math.min(200, strength + math.max(0, strength - 3) + i % 2)
            F.effect(plan.effects[n], "cast", kingSlot, kingSlot, 0, 24, math.min(3, power), power)
            n += 1
        end
        if e.battle.round >= 1 then
            for i = 0, F.sideSlots - 1 do
                if court.members[i].generation ~= 0 and court.members[i].living then
                    F.effect(plan.effects[n], "influence", 0, i, 0, 75, 3, 5)
                    n += 1
                end
            end
        end
    elseif e.actor.side == 1 then
        if not acted.fireShield then
            F.effect(plan.effects[n], "attempt", kingSlot, actor, 0, 29, 1, math.min(strength, 20))
            n += 1
        end
        if not acted.counterstrike then
            F.effect(plan.effects[n], "attempt", kingSlot, actor, 0, 58, 1, math.min(strength, 20))
        end
    elseif strength > 0 and (e.order == "move" or e.order == "melee" or e.order == "shoot" or e.order == "defend") then
        local curse = curses[if strength > 4 then 1 + G.roll(0, 3) else strength]
        F.effect(plan.effects[0], "attempt", kingSlot, actor, 0, curse, 1, math.min(strength, 20))
    end
end

return table.freeze({name = name, found = found, day = day, query = query,
    visit = visit, deploy = deploy, battle = battle})
