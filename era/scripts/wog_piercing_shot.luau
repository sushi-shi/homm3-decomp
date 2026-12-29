--!strict
--@script 19
--@option 59
-- 19 wog, option 59: Archers become Crossbowmen, and the shot of a Marksman hits what stands behind.
local api = require("./api")
local say = require("./text_wog_19").say
local c = require("./ids").creature

local function creature(e: api.Creature, r: api.CreatureResult)
    if e.id ~= c.marksman then return end
    r.attack += 2
    r.defense += 1
    r.maxDamage += 2
    r.shots = r.shots//2
    r.twice = false
end

local function description(e: api.Description, r: api.DescriptionResult)
    if e.id == c.archer then
        if e.kind == "singular" then r.text = say("wog.59.singular")
        elseif e.kind == "plural" then r.text = say("wog.59.plural")
        elseif e.kind == "creature" then r.text = say("wog.59.description") end
    elseif e.id == c.marksman and e.kind == "creature" then
        r.text = say("wog.59.description_upg")
    end
end

--       a b           The hex behind the target X, seen from the shooter. In the same row and in
--      . X .          the next ones it is one of the dots, from farther away one of a to d.
--       c d           Rows are 17 cells wide.
local function behind(source: number, target: number): number
    local x, y = target%17, target//17
    local dx, dy = math.sign(x-source%17), y-source//17
    if math.abs(dy) <= 1 then return dx end
    local step = 17*math.sign(dy)
    if dx == 0 then step += if y%2 == 0 then 1 else -1
    elseif y%2 == 0 and dx > 0 then step += 1
    elseif y%2 == 1 and dx < 0 then step -= 1 end
    return step
end

-- A one-row shot in the same column has no unique hex behind it.
local function begin(e: api.Bolt, r: api.BoltResult)
    r.hex = -1
    local step = behind(e.source, e.target)
    if step ~= 0 then r.hex = e.target + step end
    local loss = 0
    if e.unit == c.archer then loss = e.defense//10
    elseif e.unit == c.marksman then loss = e.defense//5 + 3 end
    r.defense = e.defense - math.min(loss, e.defense)
end

local function single(value: number): number
    return (string.unpack("<f", string.pack("<f", value)) :: any) :: number
end

-- Lines 201 to 238
local function piercing(e: api.Piercing, r: api.PiercingResult)
    r.percent, r.damage = 0, 0
    if e.hero then
        r.percent = ({0,10,25,50})[e.archery+1] + (if e.bow then 5 else 0)
            + (if e.string then 10 else 0) + (if e.arrows then 15 else 0)
    end
    -- A live front shield stops the bolt. The rear stack's own
    -- shield reduces damage independently.
    if not e.hits or e.frontShield >= 0 then return end
    local base = e.count*4
    if e.bless >= 0 then base = if e.bless < 2 then e.count*5 else e.count*11//2 end
    if e.curse >= 0 then base = if e.curse < 2 then e.count*2 else e.count*3//2 end
    local extra = math.clamp(base//20+e.attack-e.defense, 0, base*3)
    local amount = base + extra + base*r.percent//100
    if e.defense >= e.attack then
        amount = math.modf(single(amount*single((100 - (e.defense-e.attack)*5//2)/100)))
    end
    if e.shield >= 0 then amount = math.modf(amount/(if e.shield < 2 then 2 else 3)) end
    r.damage = math.clamp(math.modf(amount/2), 1, 2147483647)
end

return {onCreature=creature, onDescription=description, onBolt=begin, onPiercing=piercing}
