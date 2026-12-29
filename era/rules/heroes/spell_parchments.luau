--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local spell = require("./hero_spells").id

type Aim = "none" | "enemy" | "ally" | "dispel" | "teleport" | "scatter" | "obstacle" | "wall"

-- A Living Scroll must be able to cast without another player choice.
-- Global damage, siege magic and resurrection stay ordinary scrolls.
local function aim(e: E.SpellDefinition, damage: boolean): Aim
    local id = e.id
    if id == spell.quicksand or id == spell.landMine then return "scatter" end
    if id == spell.fireWall or id == spell.forceField then return "wall" end
    if id == spell.dispel then return "dispel" end
    if id == spell.teleport then return "teleport" end
    if id == spell.removeObstacle then return "obstacle" end
    if id == spell.deathRipple or id == spell.destroyUndead or id == spell.armageddon
        or id == spell.resurrection or id == spell.animateDead or id == spell.sacrifice then return "none" end
    if id < spell.magicArrow or id >= spell.clone then return "none" end
    if damage or e.karma < 0 then return "enemy" end
    if e.karma > 0 then return "ally" end
    return "none"
end

local function percent(): number
    return G.measure("chance", 0) // 100
end

local function scroll(e: E.SpellDefinition, r: E.SpellDefinitionResult)
    if e.source or e.id > spell.summonAir then return end
    local name = if r.text ~= "stock" and e.sheetName ~= "" then e.sheetName else e.name
    local target = aim(e, r.damage)
    r.scroll.target = target
    local text = T.living_scrolls
    if target == "none" then
        r.scroll.description = text.ordinary({spell = name})
        return
    end
    r.scroll.description = text.living({chance = percent(), spell = name})
    r.scroll.failure = text.noTarget({spell = name})
end

local function action(e: E.BattleAction, r: E.BattleActionResult)
    local hand = e.hand
    if hand.scrolls == 0 then return end
    if e.stage == "equipment" then
        if hand.enemy < 0 and hand.object == 54 then r.scroll = "enable" end
        return
    end
    if not hand.ready or e.battle.placement then return end
    if e.stage == "aim" and hand.targets > 0 then
        r.scroll = "aim"
        r.target = G.roll(0, hand.targets - 1)
    elseif e.stage == "round" then
        local chance = math.min(100, percent() * hand.scrolls)
        if chance == 0 or G.roll(1, 100) > chance then return end
        r.scroll = "charge"
        r.chance = chance
    elseif e.stage == "after" and e.actor.generation ~= 0 and hand.stacks > 0 and hand.chance > 0 then
        -- Only orders issued by an original stack can spend a charge.
        local order = e.requested
        if order ~= "move" and order ~= "defend" and order ~= "melee" and order ~= "shoot"
            and order ~= "wait" and order ~= "catapult" and order ~= "cast" and order ~= "cure" then return end
        if G.roll(1, 100) > hand.chance then
            r.scroll = "charge"
            r.chance = math.min(100, hand.chance + 100 // hand.stacks)
        else
            r.scroll = "cast"
            r.index = G.roll(0, hand.scrolls - 1)
        end
    end
end

return table.freeze({scroll = scroll, action = action})
