--!strict
-- WoG 31. First try an unguarded mine, then skills and finally scrolls.
local api = require("./api")
local names = require("./visits")

local function enable(_: api.Coffers, r: api.CoffersResult)
    r.scrolls = true
end

local function chest(e: api.Chest, r: api.ChestResult)
    if e.subtype ~= 5 then return end
    local v = e.roll
    local fate = 1+v[0]%5
    local a,b = r.rewards[0],r.rewards[1]
    if fate == 1 and e.mine >= 0 then
        a.kind,a.id = "mine",e.mine
        r.prompt = "Inside the chest is the deed to a mine. Its production now belongs to you."
        return
    end
    if fate <= 3 then
        local pool: {number} = {}
        for id = 0,27 do
            if (e.mastery[id]==1 or e.mastery[id]==2) and (e.warfare==0 or id~=20 and id~=27) then
                table.insert(pool,id)
            end
        end
        if #pool >= 2 then
            for i = 0,1 do
                local index = 1+v[3+i]%#pool
                local id = pool[index]
                table.remove(pool,index)
                local item = r.rewards[i]
                item.kind,item.id,item.amount = "skill",id,1+e.mastery[id]
                item.label = (if item.amount == 2 then "Advanced " else "Expert ") .. names.skill[id]
            end
            r.prompt = "Choose a secondary skill to advance."
            r.defaultChoice = v[9]%2
            return
        end
    end
    local tier = math.clamp(e.level//10+1,1,5)
    local extra = 1+v[1]%10+e.level%5
    if extra >= 10 and tier < 5 then tier += 1 end
    if extra >= 14 and tier < 5 then tier += 1 end
    local spell = e.spells[tier-1]
    r.gold = (300+100*(v[2]%7))*(if e.wealthy then 2 else 1)
    r.prompt = "The chest contains " .. tostring(r.gold) .. " gold. Choose another reward."
    a.kind,a.id,a.label = "scroll",spell,(names.spell[spell] or "Magic") .. " scroll"
    b.kind,b.amount,b.label = "mana",30*tier,tostring(30*tier) .. " spell points"
    if not e.human then b.kind,b.amount = "experience",1500 end
    r.defaultChoice = v[9]%2
end

return {onCoffers=enable, onChest=chest}
