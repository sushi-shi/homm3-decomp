--!strict
-- WoG 29, chests of the first new type.
local api = require("./api")
local names = require("./visits")
local rare = {[1]="Mercury", [3]="Sulfur", [4]="Crystals", [5]="Gems"}
local stat = {"Attack","Defense","Spell Power","Knowledge"}
local traps = {"Disease","Poison","Weakness","Slow"}
local spell = {73,71,45,54}
local resources: {[number]: boolean} = {[2]=true,[5]=true,[7]=true,[9]=true,[12]=true,[15]=true}

local function enable(_: api.Coffers, r: api.CoffersResult)
    r.traps = true
end

local function chest(e: api.Chest, r: api.ChestResult)
    if e.subtype ~= 1 then return end
    local v = e.roll
    local amount = if v[1]%100 < 2 then 6 elseif v[1]%100 > 92 then 5 else 2+v[0]%3
    if e.wealthy then amount *= 2 end
    local pos = (e.y%4)*4 + e.x%4
    local a,b = r.rewards[0],r.rewards[1]
    if pos == 0 and e.items[0] >= 0 and e.items[1] >= 0 then
        local trap = 1+v[5]%4
        if e.mastery[9] < 3 and e.mastery[24] < 3 then
            r.curses = bit32.lshift(1,trap-1)
            r.prompt = "Trapped chest! " .. traps[trap] .. " will affect your army in its next battle."
        else
            r.prompt = "Your hero disarms a trapped chest."
        end
        a.kind = "artifacts"
        r.prompt ..= "\n" .. (names.item[e.items[0]] or "Artifact") .. " and " .. (names.item[e.items[1]] or "Artifact")
        return
    elseif not resources[pos] and pos ~= 0 then
        local best,slot = 0,-1
        for i = 0,6 do
            local t = e.troops[i]
            local cost = (e.prices[i]-t.price)*t.count
            if t.unit >= 0 and e.upgrades[i] >= 0 and cost > best and cost <= 750*amount then
                best,slot = cost,i
            end
        end
        if slot >= 0 then
            a.kind,a.amount,a.label = "gold",500*amount,tostring(500*amount) .. " Gold"
            b.kind,b.id,b.amount = "upgrade",slot,e.upgrades[slot]
            b.label = "Upgrade to " .. tostring(e.troops[slot].count) .. " " .. (names.unit[b.amount] or "creatures")
            r.prompt = "Take the gold or upgrade your troops?"
            r.defaultChoice = if best >= 1000 then 1 else 0
            return
        end
    end
    local material = 2+v[2]%4
    if material == 2 then material = 1 end
    local skill = if amount <= 2 then 3 elseif amount == 3 then 1 elseif amount == 4 then
        (if v[3]%100 < 50 then 0 else 2) else v[4]%4
    local bonus = if amount >= 5 then 2 else 1
    r.prompt = "Select the rare resources or improve a primary skill."
    a.kind,a.id,a.amount,a.label = "resource",material,2*amount,tostring(2*amount) .. " " .. rare[material]
    b.kind,b.id,b.amount,b.label = "primary",skill,bonus,"+" .. tostring(bonus) .. " " .. stat[1+skill]
    r.defaultChoice = if e.level >= 5 then 1 else 0
end

local function curses(e: api.ChestCurse, r: api.ChestCurseResult)
    for i = 1,4 do
        if bit32.btest(e.mask,bit32.lshift(1,i-1)) then r.spells[i-1] = spell[i] end
    end
    r.duration = 255
end

return {onCoffers=enable, onChest=chest, onChestCurse=curses}
