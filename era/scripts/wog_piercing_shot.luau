--!strict
-- WoG 59. Resolve penetration without writing and restoring the victim's stats.
local api = require("./api")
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
        if e.kind == "singular" then r.text = "Crossbowman"
        elseif e.kind == "plural" then r.text = "Crossbowmen"
        elseif e.kind == "creature" then r.text = "Ignores 10% of the target's Defense." end
    elseif e.id == c.marksman and e.kind == "creature" then
        r.text = "Piercing bolt. Ignores 3 points and 20% of Defense and hits one enemy behind the target."
    end
end

local function defense(e: api.Defense, r: api.DefenseResult)
    if e.enemy ~= c.archer and e.enemy ~= c.marksman then return end
    local divisor, flat = if e.enemy == c.archer then 10 else 5, if e.enemy == c.archer then 0 else 3
    -- The before-action penalty and the defense query both run on a shot.
    local value = r.value
    if e.aimed then value = math.max(0, value-flat-value//divisor) end
    value -= flat
    r.value = value - (if value > 0 then value//divisor else math.ceil(value/divisor))
end

--       a b           Resolve the next hex beyond X. Adjacent rows use
--      . X .          horizontal continuation. Rows are 17 cells wide.
--       c d
local function bolt(e: api.Bolt, r: api.BoltResult)
    local x, y = e.target%17, e.target//17
    local dx, dy = math.sign(x-e.source%17), y-e.source//17
    local step = dx
    if math.abs(dy) > 1 then
        step = 17*math.sign(dy)
        if dx == 0 then step += if y%2 == 0 then 1 else -1
        elseif y%2 == 0 and dx > 0 then step += 1
        elseif y%2 == 1 and dx < 0 then step -= 1 end
    end
    local hit = e.target+step
    if step ~= 0 and hit > 0 and hit < 186 and hit%17 ~= 0 and hit%17 ~= 16 then r.hex = hit end
end

local function piercing(e: api.Piercing, r: api.PiercingResult)
    if e.primaryShield then return end
    local base = e.count*4
    if e.bless >= 0 then base = if e.bless < 2 then e.count*5 else e.count*11//2 end
    if e.curse >= 0 then base = if e.curse < 2 then e.count*2 else e.count*3//2 end
    local extra = math.clamp(base//20+e.attack-e.defense,0,base*3)
    local percent = ({0,10,25,50})[e.archery+1]
    if e.bow then percent += 5 end
    if e.string then percent += 10 end
    if e.arrows then percent += 15 end
    local raw = base+extra+base*percent//100
    local reduction = math.max(0,e.defense-e.attack)*5//2
    local amount = raw*math.max(0,100-reduction)//100
    if e.shield >= 0 then amount //= if e.shield < 2 then 2 else 3 end
    r.damage = math.min(amount,2147483647)
end

return {onCreature=creature, onDescription=description, onDefense=defense, onBolt=bolt, onPiercing=piercing}
