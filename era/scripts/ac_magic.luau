--!strict
--@library
-- The table of the spells at the start of a map.
local api=require("./api")
local data=require("./ac_magic_data")

local function spell(e:api.SpellDefinition,r:api.SpellDefinitionResult)
    local row=data.spells[e.id]
    if not row then return end
    r.level,r.schools,r.power=row[1],row[2],row[7]
    for i=0,3 do r.cost[i],r.effect[i],r.value[i]=row[3+i],row[8+i],row[21+i] end
    for i=0,8 do r.probability[i]=row[12+i] end
    -- 20253 Fire Wall and Land Mine count as damage spells.
    if e.id==11 or e.id==13 then r.damage=true end
    r.text="classes"
end

return {spell=spell}
