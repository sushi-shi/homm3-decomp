--!strict
-- ERA Scripts 757. Draw a name without replacement until all sixteen were used.
local api = require("./api")
local t = require("./english").es757
local names = {t.name0,t.name1,t.name2,t.name3,t.name4,t.name5,t.name6,t.name7,
    t.name8,t.name9,t.name10,t.name11,t.name12,t.name13,t.name14,t.name15}
local factions = {"Castle","Rampart","Tower","Inferno","Necropolis","Dungeon","Stronghold","Fortress","Conflux"}
local rare = {5,4,5,1,1,3,4,3,1}
local resource = {"wood","mercury","ore","sulfur","crystal","gems","gold"}

local function rebuild(e: api.DragonTown, r: api.DragonTownResult)
    if e.towns >= 48 then
        r.message = t.dlg1 .. t.tooManyTowns
        return
    end
    if not e.clear then
        r.message = t.dlg1 .. t.tooNarrow
        return
    end
    local used = if e.used == 65535 then 0 else e.used
    local free: {number} = {}
    for i = 0, 15 do
        if not bit32.btest(used, 2^i) then table.insert(free, i) end
    end
    local pick = free[1 + e.roll * #free // 32768]
    r.name = names[pick+1]
    r.names = used + 2^pick
    r.guild, r.fort = 3, 3
    r.build = true
    local label: {string} = {}
    for i = 0, 6 do
        local price = if i == 6 then 30000 elseif i == 0 or i == 2 then 30 elseif i == rare[e.faction+1] then 20 else 15
        r.price[i] = price
        if price > e.stock[i] then r.build = false end
        table.insert(label, tostring(price) .. " " .. resource[i+1])
    end
    r.message = t.dlg2 .. "\n\n{" .. r.name .. " (" .. factions[e.faction+1] .. ")}\n" ..
        table.concat(label, ", ") .. (if r.build then t.ask else t.notEnoughRes)
end
return { onDragonTown = rebuild }
