--!strict
-- Living Scrolls: a scroll that a hero wears may cast its spell for free in a
-- battle against wandering monsters.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local H = require("../api/hex")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local spell, text = C.spell, T.living_scrolls
local game = W.game

-- The chance in percent that a scroll casts after the next order.
local charge = State.battle("living_scrolls.charge")

type Aim = "none" | "enemy" | "ally" | "dispel" | "teleport" | "trap" | "hex"

-- A Living Scroll must be able to cast without another player choice.
-- Global damage, siege magic and resurrection stay ordinary scrolls.
local ordinary = {
    spell.deathRipple, spell.destroyUndead, spell.armageddon, spell.resurrection, spell.animateDead, spell.sacrifice,
}
local function aim(id: number, damaging: boolean, hostile: boolean, helpful: boolean): Aim
    if id == spell.quicksand or id == spell.landMine then return "trap" end
    if id == spell.fireWall or id == spell.forceField or id == spell.removeObstacle then return "hex" end
    if id == spell.dispel then return "dispel" end
    if id == spell.teleport then return "teleport" end
    if id < spell.magicArrow or id >= spell.clone or table.find(ordinary, id) then return "none" end
    if damaging or hostile then return "enemy" end
    return if helpful then "ally" else "none"
end

local function known(id: number): Aim
    local traits = game:spell(id)
    return if traits then aim(id, traits.damaging, traits.hostile, traits.helpful) else "none"
end

local function percent(): number
    return G.measure("chance", 0) // 100
end

local function scroll(e: E.SpellDefinition, r: E.SpellDefinitionResult)
    if e.source or e.id > spell.summonAir then return end
    local name = if r.text ~= "stock" and e.sheetName ~= "" then e.sheetName else e.name
    r.scroll = if aim(e.id, r.damage, e.karma < 0, e.karma > 0) == "none" then text.ordinary({spell = name}) else text.living({chance = percent(), spell = name})
end

-- The spells of the Living Scrolls that the attacker wears and that nothing
-- on the field holds back.
local function hand(battle: W.Battle): {number}
    local found: {number} = {}
    local hero, place = battle:hero(0), battle.place
    if not hero or battle:player(1) or not place or place.kind ~= C.object.monster
        or not battle.magic or battle.ground == C.ground.cursedGround then return found end
    local cloaked = false
    for side = 0, 1 do
        local one = battle:hero(side)
        if one and one:wears(C.item.recantersCloak) then cloaked = true end
    end
    for _, piece in ipairs(hero.worn) do
        local traits = if piece.artifact == C.item.spellScroll then game:spell(piece.spell) else nil
        if traits and known(traits.id) ~= "none" and not (cloaked and traits.level > 2) then table.insert(found, traits.id) end
    end
    return found
end

local function ready(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    charge:set(battle, 0)
    local chance = math.min(100, percent() * #hand(battle))
    if chance > 0 and G.roll(1, 100) <= chance then charge:set(battle, chance) end
end

-- Try the choices in a random order until the spell finds a target.
local function attempt(choices: {number}, cast: (number) -> boolean): boolean
    while #choices > 0 do
        if cast(table.remove(choices, G.roll(1, #choices)) or 0) then return true end
    end
    return false
end

local function members(battle: W.Battle, side: number, id: number): {number}
    local found: {number} = {}
    for _, stack in ipairs(battle:stacks(side)) do
        if stack.alive and stack:accepts(id, 0) and (side == 0 or not stack.disabled) then table.insert(found, stack.hex) end
    end
    return found
end

local function field(battle: W.Battle, open: boolean): {number}
    local found: {number} = {}
    for hex = 0, H.cells - 1 do
        if H.valid(hex) and (not open or battle:free(hex)) then table.insert(found, hex) end
    end
    return found
end

local function cast(battle: W.Battle, id: number): boolean
    local function at(hex: number): boolean
        return battle:castScroll(0, id, hex, -1)
    end
    local way = known(id)
    if way == "ally" then return attempt(members(battle, 0, id), at) end
    if way == "hex" then return attempt(field(battle, false), at) end
    if way == "trap" then
        local free = field(battle, true)[1]
        return free ~= nil and at(free)
    end
    if way == "dispel" then
        -- An Advanced caster can also free an enemy from a blessing.
        local hero = battle:hero(0)
        local side = if hero and hero:mastery(id) >= 2 then G.roll(0, 1) else 0
        if attempt(members(battle, side, id), at) then return true end
        return hero ~= nil and hero:mastery(id) >= 2 and attempt(members(battle, 1 - side, id), at)
    end
    if way == "teleport" then
        return attempt(members(battle, 0, id), function(hex: number): boolean
            return attempt(field(battle, true), function(landing: number): boolean
                return battle:castScroll(0, id, hex, landing)
            end)
        end)
    end
    return attempt(members(battle, 1, id), function(hex: number): boolean
        if id ~= spell.frostRing then return at(hex) end
        -- Frost Ring leaves its center untouched. Aim beside the chosen
        -- stack so at least that stack lies within the ring.
        return attempt(H.neighbors(hex), at)
    end)
end

-- Only orders issued by an original stack can spend a charge.
local orders = {"move", "defend", "melee", "shoot", "wait", "wall", "creatureSpell", "heal"}
local function release(e: E.Ordered, _: E.OrderedResult)
    local battle = e.battle
    local chance = charge:get(battle)
    if chance == 0 or battle.placement or not e.stack or not table.find(orders, e.order) then return end
    local standing = 0
    for side = 0, 1 do
        local fighting = false
        for _, stack in ipairs(battle:stacks(side)) do
            if not stack.alive then continue end
            standing += 1
            if not stack:is(C.trait.machine) then fighting = true end
        end
        if not fighting then return end
    end
    local spells = hand(battle)
    if #spells == 0 then return end
    if G.roll(1, 100) > chance then
        charge:set(battle, math.min(100, chance + 100 // standing))
        return
    end
    -- The attempt spends this round's charge even without a legal target.
    charge:set(battle, 0)
    local id = spells[G.roll(1, #spells)]
    if cast(battle, id) then return end
    local traits = game:spell(id)
    W.ui:log(text.noTarget({spell = if traits then traits.name else ""}))
end

return table.freeze({scroll = scroll, ready = ready, release = release})
