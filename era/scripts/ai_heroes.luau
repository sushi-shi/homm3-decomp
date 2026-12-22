--!strict
--@library
-- Ameranth's specialty multipliers apply to the value of a hero level.
local api = require("./api")
local id = require("./ids")
local s, m, spell = id.skill,id.creature,id.spell
local weak = {s.navigation,s.mysticism,s.eagleEye,s.estates,s.artillery,s.intelligence}
local strong = {s.logistics,s.armorer,s.offence,s.resistance,s.necromancy}
local troops = {m.ballista,m.troglodyte,m.imp,m.gnoll,m.dwarf,m.walkingDead,m.goblin}
local exceptions = {spell.chainLightning,spell.haste,spell.meteorShower,spell.stoneSkin}
local function specialty(kind:number,subject:number):number
    if kind==0 then
        if table.find(weak,subject) then return 30 end
        if table.find(strong,subject) then return 120 end
    elseif kind==1 or kind==4 then
        if table.find(troops,subject) then return if kind==1 then 35 else 65 end
        if subject==m.demon or subject==m.skeleton then return if kind==1 then 120 else 150 end
        if kind==4 and api.profile.wog_specialization~=nil then return 115 end
    elseif kind==2 then return 25
    elseif kind==3 then
        return if not api.profile.es_remagic and table.find(exceptions,subject) then 35 else 65
    elseif kind==5 and subject==2 then return 150
    elseif kind==8 and subject==1 then return 35 end
    return 100
end
return table.freeze({specialty=specialty})
