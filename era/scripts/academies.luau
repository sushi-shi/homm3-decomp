--!strict
--@library
local api = require("./api")
local util = require("./visits")
local stats = {"Attack","Defense","Spell Power","Knowledge"}

local function charge(e: api.Visit, r: api.VisitResult, price: number): boolean
    if price > e.funds[6] then r.prompt = "You need more gold."; return false end
    r.funds[6] = -price
    r.personal[0] = e.day
    return true
end

local function price(e: api.Visit, stat: number): number
    if not e.human then return 0 end
    return math.max(0, e.base[stat] - (if stat > 1 then 1 else 0)) * 500
end

local function study(e: api.Visit, r: api.VisitResult, first: number, skill: number, option: number): boolean
    if e.personal[0] == e.day then r.prompt = "Come back tomorrow for another lesson."; return true end
    if option == -1 then
        r.action, r.phase = "menu", 1
        for i = 0, 1 do
            r.choices[i] = stats[first+i+1] .. " +1  (" .. tostring(price(e,first+i)) .. " gold)"
        end
        r.choices[2] = util.skill[skill] .. "  (3000 gold)"
    elseif option < 2 then
        local stat = first+option
        if e.power[stat] >= 99 then r.prompt = "You have nothing more to learn."
        elseif charge(e,r,price(e,stat)) then r.power[stat] = 1 end
        return true
    elseif option == 2 then
        if e.mastery[skill] == 3 then r.prompt = "You are already an expert."
        elseif e.mastery[skill] == 0 and e.freeSlots == 0 then r.prompt = "There is no room for another skill."
        elseif charge(e,r,3000) then r.skill, r.rank = skill, e.mastery[skill] + 1 end
        return true
    end
    return false
end

return table.freeze({study=study, charge=charge})
