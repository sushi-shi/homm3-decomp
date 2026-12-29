--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local words = T.cards_of_prophecy

local faces = table.freeze({words.invertedAce, words.ace, words.page, words.knight, words.queen, words.king})
local suits = table.freeze({words.swords, words.pentacles, words.wands, words.cups})
local inverted = table.freeze({words.emperor, words.empress, words.magician, words.hermit})

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.kind == "artifact" and e.id == C.item.cardsOfProphecy then
        r.text ..= "\n\n" .. words.effect()
    end
end

-- The Fool chooses uniformly among all other orders, including orders
-- whose values happen to coincide. Keep Power and Knowledge positive.
local function shuffled(initial: {number}): {number}
    local choices: {{number}} = {}
    for attack = 1, 4 do
        for defense = 1, 4 do
            if defense == attack then continue end
            for power = 1, 4 do
                if power == attack or power == defense then continue end
                if attack == 1 and defense == 2 and power == 3 then continue end
                local knowledge = 10 - attack - defense - power
                if initial[power] < 1 or initial[knowledge] < 1 then continue end
                table.insert(choices, {initial[attack], initial[defense], initial[power], initial[knowledge]})
            end
        end
    end
    return choices[1 + G.roll(0, #choices - 1)]
end

local function minimum(stat: number): number
    return if stat >= 3 then 1 else 0
end

local function project(initial: {number}, limit: number, draw: number): ({number}, string)
    local result = table.clone(initial)
    if draw < 24 then
        local stat = draw % 4 + 1
        local face = draw // 4
        result[stat] = G.measure("power", initial[stat], {rank = face, low = minimum(stat), high = limit})
        return result, words.suit({face = faces[face + 1](), suit = suits[stat]()})
    elseif draw == 24 then
        local average = (initial[1] + initial[2] + initial[3] + initial[4] + 3) // 4
        return {average, average, average, average}, words.hierophant()
    elseif draw == 25 then
        return shuffled(initial), words.fool()
    end

    local sacrificed = draw - 26 + 1
    local floor = minimum(sacrificed)
    local share = G.measure("reward", initial[sacrificed] - floor, {high = limit})
    for stat = 1, 4 do
        result[stat] = if stat == sacrificed then floor else initial[stat] + share
    end
    return result, words.inverted({card = inverted[sacrificed]()})
end

local function mana(knowledge: number, intelligence: number): number
    -- Capacity is rounded to single precision before dropping the fraction.
    local value = G.fromBits(G.toBits(knowledge * 10 * intelligence))
    return (math.modf(value))
end

local function draw(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage ~= "effects" or not e.cards or e.remote then return end
    local limit = if e.unsignedStats then 249 else 99
    local initial: {number} = {}
    for stat = 1, 4 do
        local value = e.power[stat - 1]
        initial[stat] = if value > 0 and (not e.unsignedStats or value <= limit)
            then math.min(value, limit) else minimum(stat)
    end
    local projected, card = project(initial, limit, G.roll(0, if e.difficulty <= 1 then 25 else 29))
    for stat = 1, 4 do
        projected[stat] = math.clamp(projected[stat], minimum(stat), limit)
        if projected[stat] ~= initial[stat] then
            r.change[stat - 1] = projected[stat] - e.power[stat - 1]
        end
    end

    -- The draw happens once per encounter. An opposing mana seal releases
    -- its own share before this Knowledge loan is settled.
    local intelligence = G.fromBits(e.intelligenceBits)
    local gained = mana(projected[4], intelligence) - mana(initial[4], intelligence)
    r.mana = math.clamp(gained, -math.max(0, e.mana), 32767 - e.mana)
    r.borrowed = r.mana
    r.artifact = C.item.cardsOfProphecy
    r.notice = words.draw({
        card = card, hero = e.hero, attack = projected[1], defense = projected[2],
        power = projected[3], knowledge = projected[4],
    })
end

return table.freeze({draw = draw, describe = describe})
