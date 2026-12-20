--!strict
-- WoG 28. Magic schools and Wisdom have double weight.
local api = require("./api")
local util = require("./visits")
local school = require("./academies")
local magic = {7,8,11,14,15,16,17,18,24,25,7,14,15,16,17}
local prices = {
    700,300,500,400,100,400,2000,1000,2000,2000,
    300,300,300,200,600,600,800,1000,2000,1700,
    700,600,1000,1500,500,400,1700,500,300,800,
    100,100,100,100,1000,600,500,600,2000,1200,
    1500,600,500,500,700,600,400,600,1700,200,
    500,200,200,800,800,800,500,1800,1300,1700,
    300,800,1000,800,100,1500,1200,1200,1200,1200,
}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 62 then
        r.name = "School of Wizardry"
        r.hint = "Study magic or copy a spell from a scroll."
    end
end

local function spellOfTheDay(e: api.Visit): number
    local level = e.day*11//7%4+1
    local choices: {number} = {}
    for spell = 0, 69 do
        if e.allowed[spell] and e.spellLevel[spell] == level then table.insert(choices,spell) end
    end
    if #choices == 0 then return 15 end
    return choices[e.daily//15 % #choices+1]
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 62 then return end
    local option = if e.human then e.choice else e.roll[0]%5
    if e.phase >= 2 then option = 4 end
    if school.study(e,r,2,magic[e.daily%#magic+1],option) then return end
    local spell = spellOfTheDay(e)
    local book = if e.spellbook then 0 else 250
    local price = prices[spell+1]*(if e.human then 5 else 1) + book
    if option < 0 then
        r.prompt = "Choose a lesson. A new spellbook costs 250 gold and is included if needed."
        r.choices[3] = util.spell[spell] .. "  (" .. tostring(price) .. " gold)"
        r.choices[4] = "Learn a spell from a scroll"
        return
    elseif option == 3 then
        if not e.allowed[spell] or e.learned[spell] then r.prompt = "You cannot learn this spell."; return end
        if e.human and e.mastery[7]+2 < e.spellLevel[spell] then
            r.prompt = "Improve Wisdom to learn this spell."
            return
        end
    else
        if e.mastery[7] < 3 then r.prompt = "Copying scrolls requires Expert Wisdom."; return end
        local choices: {number} = {}
        local labels: {string} = {}
        for id = 0, 69 do
            if e.learned[id] or not e.allowed[id] then continue end
            for slot = 0, 63 do
                if e.items[slot].id == 1 and e.items[slot].scroll == id then
                    table.insert(choices,slot)
                    table.insert(labels, util.spell[id] .. "  (" .. tostring(prices[id+1]+book) .. " gold)")
                    break
                end
            end
        end
        if #choices == 0 then r.prompt = "There is nothing to copy."; return end
        if e.human and (e.phase == 1 or e.choice == 7) then
            r.prompt = "Which scroll should be transcribed into your spellbook?"
            util.page(r,labels,(e.phase-1)*7+1,e.phase+1)
            return
        end
        local slot = choices[if e.human then (e.phase-2)*7+e.choice+1 else 1]
        spell = e.items[slot].scroll
        price = prices[spell+1]+book
        if price <= e.funds[6] then r.remove = slot end
    end
    if school.charge(e,r,price) then
        if not e.spellbook then r.artifact = 0 end
        r.spell = spell
    end
end
return {onLandmark=register, onVisit=visit}
