--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local W = require("../api/world")
local State = require("../api/state")
local Guard = require("./guard_helpers")
local Lines = require("../battle/rank_lines")
local game, trait = W.game, C.trait

-- Wild guards fight with a rank and with abilities that they have for one
-- battle only. A leader whom they found on the way does not change that.
local function encounter(battle: W.Battle): "guard" | "bank" | "chamber" | "other"
    if battle:player(1) or (battle.town and battle.town.owner) then return "other" end
    local place = battle.place
    if battle.town then return Guard.encounter(Guard.sites.town, 0) end
    return if place then Guard.encounter(place.kind, place.subtype) else "other"
end

-- Without lasting experience there are ranks in fights against them alone.
local function temporary(battle: W.Battle): boolean
    return (G.enabled("neutral_training") or G.enabled("veteran_guards") or G.enabled("guard_talents"))
        and encounter(battle) ~= "other"
end

local function guards(battle: W.Battle, stack: W.Stack): boolean
    return stack.side == 1 and not stack:is(trait.summoned) and not stack:is(trait.clone) and Guard.soldier(stack.creature)
        and encounter(battle) ~= "other"
end

-- It never takes an earned rank away.
local function rank(battle: W.Battle, stack: W.Stack): number
    if not guards(battle, stack) then return 0 end
    if G.enabled("veteran_guards") then return 10 end
    if not G.enabled("neutral_training") or encounter(battle) == "chamber" then return 0 end
    local days = G.measure("duration", 0, {
        of = "neutral_training", rank = math.max(1, stack.tier), level = 1 + game.difficulty, low = 1,
    })
    local hero = battle:hero(0)
    local level = if hero then hero.level else 1
    return math.min(math.max(0, game.day - 1) // days, math.clamp(level + game.difficulty, 1, 10))
end

-- What a guard can draw: a kind, a detail and a level of the table of ranks.
-- The third entry is the second one again and is never drawn.
local function one(kind: string, detail: string | number, level: number): Lines.Line
    return Lines.plain(kind, if type(detail) == "string" then string.byte(detail) else detail, level)
end
local drawn: {Lines.Line} = {
    one("f", "D", 1), one("L", 29, 30), one("L", 29, 30), one("j", 16, 50), one("c", 78, 100), one("f", "F", 1),
    one("f", "c", 1), one("f", "R", 1), one("e", "=", 100), one("l", 114, 25), one("f", "b", 1), one("K", 15, 75),
    one("f", "s", 1), one("f", "B", 1), one("f", "A", 1), one("f", "E", 1), one("f", "r", 1), one("j", 15, 50),
    one("k", 15, 50), one("k", 21, 25), one("K", 50, 50), one("j", 52, 50), one("j", 45, 50), one("w", "m", 1),
    one("a", 74, 20), one("K", 17, 25), one("w", "E", 1), one("s", 30, 0), one("g", "%", 50), one("W", "+", 30),
}

-- The draw of each place, kept for a battle that is fought again: up to four
-- numbers from 1 to 30 in base 31, and the creature above them.
local picks: {State.Saved<W.Battle>} = {}
for slot = 1, 7 do picks[slot] = State.battle("guard_talents.picks." .. tostring(slot)) end
local span = 31 ^ 4

local function numbers(code: number): {number}
    local list: {number} = {}
    while code > 0 do
        table.insert(list, code % 31)
        code //= 31
    end
    return list
end

local function draw(stack: W.Stack): number
    local own = Lines.of(stack.creature)
    local available: {number} = {}
    for n, line in ipairs(drawn) do
        if n == 3 or Lines.has(own, line.kind, line.detail) or (n == 17 and stack.casts > 3)
            or ((n == 13 or n == 16) and stack.shots <= 0) then continue end
        table.insert(available, n)
    end
    local code = 0
    for i = 0, math.min(Lines.most - #own, if G.enabled("veteran_guards") then 4 else 2) - 1 do
        if #available == 0 then break end
        local pos = 1 + G.roll(0, #available - 1)
        code += available[pos] * 31 ^ i
        available[pos] = available[#available]
        table.remove(available)
    end
    return code
end

-- What a stack draws as it is formed, 0 for nothing.
local function gifts(stack: W.Stack): number
    local battle = game.battle
    if not battle or stack.slot == 0 or not G.enabled("guard_talents") or not guards(battle, stack) then return 0 end
    local field = picks[stack.slot]
    local code = field:get(battle)
    if code // span ~= stack.creature + 1 then
        if battle.attempt > 1 then return 0 end
        code = (stack.creature + 1) * span + draw(stack)
        field:set(battle, code)
    end
    -- One spell is what a reborn stack needs to rise again.
    for _, n in ipairs(numbers(code % span)) do
        if n == 17 and stack.casts <= 0 then stack.casts = 1 end
    end
    return code % span
end

-- The lines of such a draw.
local function linesOf(code: number): {Lines.Line}
    local found: {Lines.Line} = {}
    for _, n in ipairs(numbers(code)) do table.insert(found, drawn[n]) end
    return found
end

return table.freeze({temporary = temporary, rank = rank, gifts = gifts, linesOf = linesOf})
