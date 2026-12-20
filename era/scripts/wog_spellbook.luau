--!strict
-- WoG 27. Luck and Wisdom raise the highest tier in a recovered book.
local api = require("./api")
local draw = require("./framework").draw
local util = require("./visits")

local function axis(n: number): number
    return if n < 1 or n > 255 then 255 else n
end

local function loot(e: api.SpellLoot, r: api.SpellLootResult)
    local seed = e.seed*255*axis(e.x)*255*axis(e.y) + (if e.z < 1 then e.seed else e.z)
    local _, roll = draw(seed,0,9)
    local rank = math.clamp(roll + e.luck + e.wisdom*2 - 6, 0, 9)
    local counts = {3,3,if rank > 3 then 2 else 0,if rank > 6 then 2 else 0,if rank == 9 then 1 else 0}
    local cursor = 0
    local names: {string} = {}
    for tier = 5,1,-1 do
        if counts[tier] == 0 then continue end
        local pool: {number} = {}
        for id = 0,69 do
            -- The three level-two calls have restrictBanned=0.
            if id ~= 57 and e.levels[id] == tier and (tier == 2 or e.allowed[id]) then
                table.insert(pool,id)
            end
        end
        for _ = 1,math.min(#pool,counts[tier]) do
            local index = e.random[cursor]%#pool+1
            cursor += 1
            local id = pool[index]
            r.learn[id] = true
            table.insert(names,util.spell[id])
            table.remove(pool,index)
        end
    end
    if e.human and #names > 0 then r.notice = "The book contains " .. table.concat(names,", ") .. "." end
end
return {onSpellLoot=loot}
