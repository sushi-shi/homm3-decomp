--!strict
-- WoG 56. Conversion uses the full HP of every living creature.
local api = require("./api")
local valid = require("./wog").valid
local original = require("./ids").creature.earthMessenger

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= original then return end
    if e.kind == "singular" then r.text = "Metamorph"
    elseif e.kind == "plural" then r.text = "Metamorphs"
    elseif e.kind == "creature" then
        r.text = "Transforms on its first turn and copies the type of a defeated opponent."
    end
end

local function change(e: api.Metamorph, r: api.MetamorphResult)
    if e.origin ~= original or e.count == 0 or e.unit < 0 then return end
    local strength = e.hp[e.unit]*e.count
    local id = e.victim
    if e.phase == "end" then
        if e.hp[original] <= 0 then return end
        r.unit = original
        r.count = if e.current == e.count then e.initial else math.clamp(strength//e.hp[original],1,e.initial)
        return
    elseif e.phase == "turn" then
        if e.unit ~= original then return end
        local pool: {number} = {}
        for i = 0,196 do
            if valid(i) and i ~= original and e.hp[i] > 0 and e.hp[i] <= strength and e.level[i] >= 1
                and e.level[i] <= 5 then table.insert(pool,i) end
        end
        if #pool == 0 then return end
        id = pool[1+e.pick%#pool]
    end
    if not valid(id) or id == e.unit or id == original or e.hp[id] <= 0 or e.hp[id] > strength then return end
    r.unit,r.count = id,math.min(2147483647,strength//e.hp[id])
end

local function traits(e: api.VeteranTrait, r: api.VeteranTraitResult)
    if e.unit == original and e.rank > 0 then
        r.resistance = e.rank*5
        r.regenerate = 75
        r.healing = 30+e.rank*5
    end
end

return {onMetamorph=change, onDescription=describe, onVeteranTrait=traits}
