--!strict
--@script 8
--@option 70
-- WoG 70. A guarded chamber: the Undead King, his court, and troops that come
-- in later rounds.
-- state: 0 the king's initial strength, 1 empty (no guard on the map), 2 the
-- weeks the chamber has waited, or the days until it fills again (option 235).
local api = require("./api")
local actions = require("./visit_actions")
local wog = require("./wog")
local framework = require("./framework")
local say = require("./text_wog_8").say
local name = require("./text_wog_9000_wog_stdlib").say("wog.70.objName")
local ids = require("./ids")
local m, spell = ids.creature, ids.spell
local monsterIcon, goldIcon, gold, mithril = 21, 6, 6, 7

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 15 then r.name = name end
end

-- FU670 opens both placed and generated chambers on the first morning.
-- The initial strength stays fixed across victories and refills.
local function found(e: api.SiteStart, r: api.SiteStartResult)
    if e.site == 15 then r.state[0] = api.draw(1, 4) end
end

local function hint(e: api.LandmarkView): string?
    if e.site == 15 then return wog.siteHint(70, e.seen, e.state[1] ~= 0) end
    return nil
end

-- Lines 64 to 137. Computer players leave the chamber alone.
local function visit(e: api.Visit, r: api.VisitResult)
    if not e.human then r.reply = "refuse"; return end
    r.seen = true
    if e.phase == 0 then
        if e.state[1] ~= 0 then r.prompt = say("wog.70.visited"); return end
        r.action, r.phase, r.prompt = "ask", 1, say("wog.70.greeting")
        r.pictures[0].kind, r.pictures[0].id = monsterIcon, m.powerLich
        r.choices[0] = say("wog.70.name")
        return
    end
    local strength = e.state[0] + e.state[2]
    if e.phase == 1 then
        if e.choice ~= 1 then return end
        r.action, r.phase, r.enemy, r.quantity, r.severity = "battle", 2, m.powerLich, 1, strength
        return
    end
    if not e.victory then return end
    local ghosts = (strength + 1) * 10
    r.payment.change[gold] = strength * 3000 + 6000
    if e.mithril then r.payment.change[mithril] = strength * 2 + 2 end
    r.prompt = say("wog.70.reward", {number = ghosts})
    r.pictures[0].kind, r.pictures[0].id = goldIcon, r.payment.change[gold]
    -- Lines 100 to 118: the Mithril stands between the gold and the ghosts.
    local last = 1
    if e.mithril then
        r.pictures[1].kind, r.pictures[1].id = mithril, r.payment.change[mithril]
        last = 2
    end
    r.pictures[last].kind, r.pictures[last].id = monsterIcon, ghosts * 65536 + m.ghost
    r.joiner, r.joining = m.ghost, ghosts
    -- Clear the Pyramid guard for every subsequent visitor.
    r.closed = true
    r.state[1], r.state[2] = 1, 28
end

type Hexes = {number}
local function deploy(e: api.BattleDeploy, r: api.BattleDeployResult)
    if e.site ~= 15 then return end
    local d = e.severity
    if e.stage == "guards" then
        local n = 0
        local function add(id: number, qty: number, positions: Hexes)
            for _, hex in positions do
                local stack = r.arrivals.stacks[n]
                stack.unit, stack.count, stack.hex = id, math.min(1000000, qty), hex
                n += 1
            end
        end
        add(m.dreadKnight, d+1, {41,47,143,149})
        add(m.wraith, 2*d+1, {6,8,10,176,178,180})
        add(m.lich, 10*d, {94})
        return
    end
    if e.stage ~= "arena" then return end
    -- Lines 170 to 210
    r.setTerrain = true
    local terrain = r.terrain
    terrain.fog, terrain.noTactics = true, true
    local king = terrain.champion
    king.slot, king.unit, king.counters = 21, m.powerLich, 5000
    king.hp, king.speed, king.twice = 400 + 200*d, 50, true
    king.flying, king.melee, king.adjacent, king.freeAttack, king.fire = d >= 3, d >= 3, d >= 4, d >= 4, d >= 6
    king.bonus = 2*d*(if d >= 4 then 3 elseif d >= 3 then 2 else 1)
    local k = 0
    local function wall(id: number, positions: Hexes)
        for _, hex in positions do
            terrain.walls[k].id, terrain.walls[k].hex = id, hex
            k += 1
        end
    end
    wall(65, {59,127,89,97})
    wall(34, {3,5,7,9,11,13,173,175,177,179,181,183})
    wall(62, {21,24,26,27,30,157,160,162,163,166})
    wall(61, {75,79,109,113})
end

-- The spells for a creature of the visitor that moves, defends or attacks.
local ailments = {[0]=52, 47, 45, 50}


local function ailment(e: api.BattleAction): number
    local site = e.scene
    if site.severity <= 4 then return ailments[site.severity - 1] end
    local index = e.actor.slot
    local shift = index*21//12 + e.battle.round*12 + index
    local seed = wog.seed(site.seed, site.place[0], site.place[1], site.place[2]) + shift
    local _, pick = framework.draw(seed % 4294967296, 0, 3)
    return ailments[pick]
end

local function battle(e: api.BattleAction, r: api.BattleActionResult)
    if e.stage ~= "order" or e.scene.site ~= 15 or e.order == "spell" then return end
    local scene, plan = e.scene, r.scene
    local king = scene.members[21]
    if king.generation == 0 or king.generation ~= scene.champion or king.unit ~= m.powerLich then return end
    if e.actor.generation == 0 or e.actor.count == 0 then return end
    local d, round = scene.severity, e.battle.round
    local actor = e.actor.side * 21 + e.actor.slot
    if scene.members[actor].generation ~= e.actor.generation then return end
    local n = 0
    local function nextEffect(): api.SceneEffect
        n += 1
        return plan.effects[n-1]
    end
    local function add(id: number, qty: number, positions: Hexes)
        for i, hex in positions do
            local stack = plan.stacks[i-1]
            stack.unit, stack.count, stack.hex = id, math.min(1000000, qty), hex
        end
    end
    if actor == 21 then
        plan.title = say("wog.70.name")
        for i = 0, math.min(3, d) - 1 do
            local wave = nextEffect()
            local power = math.min(200, d + math.max(0, d-3) + i%2)
            wave.op, wave.source, wave.target = "cast", 21, 21
            wave.spell, wave.rank, wave.power = spell.deathRipple, math.min(3, power), power
        end
        if round == 1 then
            plan.clear = true
            add(m.lich, api.draw(1, 10) + d, {60,128,90,98})
        elseif round > 1 then
            for target = 0, 20 do
                if scene.members[target].generation == 0 then continue end
                local age = nextEffect()
                age.op, age.target, age.spell, age.rank, age.power = "influence", target, 75, 3, 5
            end
            if round == 2 and scene.expanded then add(m.ghost, 6*d*scene.level + round, {4,12,174,182}) end
        end
    elseif e.actor.side == 1 then
        local stack = scene.members[actor]
        for _, id in {spell.fireShield, spell.counterstrike} do
            if (id == spell.fireShield and stack.fireShield)
                or (id == spell.counterstrike and stack.counterstrike) then continue end
            local ward = nextEffect()
            ward.op, ward.source, ward.target = "cast", 21, actor
            ward.spell, ward.rank, ward.power = id, 1, math.clamp(d, 1, 20)
        end
    elseif d > 0 and (e.order == "move" or e.order == "melee" or e.order == "shoot" or e.order == "defend") then
        local curse = nextEffect()
        curse.op, curse.source, curse.target = "attempt", 21, actor
        curse.spell, curse.rank, curse.power = ailment(e), 1, math.clamp(d, 1, 20)
    end
end

return {onLandmark=register, onSiteStart=found, onAdventureQuery=actions.hint(hint), onVisit=actions.site(15, visit),
        onBattleDeploy=api.at(295, deploy), onBattleAction=api.at(899, battle)}
