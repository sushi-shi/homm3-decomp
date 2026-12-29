--!strict
--@script 75
--@option 103
-- WoG 103. A spell of one's choice at every level.
local api = require("./api")
local wog = require("./wog")
local say = require("./text_wog_75").say

local function setup(_: api.FactionSetup,r: api.FactionSetupResult)
    r.options.eagle = true
end

local skill = require("./ids").skill

local function teach(e: api.HeroLevel,r: api.HeroLevelResult)
    if e.phase ~= "enter" or e.setup or e.ranks[skill.eagleEye] == 0 then return end
    r.action = "spell"
    local wisdom = math.min(3,e.ranks[skill.wisdom])
    if not e.book then
        if e.interactive then r.prompt = say(103026) end
        return
    end
    local highest = math.min(1+e.ranks[skill.eagleEye],2+wisdom,4)
    local spells: {number} = {}
    for id=0,69 do
        if e.spells[id]>=0 and e.spells[id]<=highest then table.insert(spells,id) end
    end
    if #spells==0 then
        -- The skill stays when it does more than this, or when Wisdom can still grow.
        local p = api.profile
        local other = p.wog_eagle_eye_ii or p.advanced_classes or p.es_elemental_suppression
        if other==nil and (wisdom>=2 or (wisdom==0 and not e.vacant)) then
            r.retire = true
            if e.interactive then
                r.prompt = say(103046,{Z70=e.name,Z72=say(if e.female then 103043 else 103041),
                    Z73=say(if e.female then 103045 else 103044)})
            end
        end
        return
    end
    if #spells>2 then wog.shuffle(spells) end
    r.first,r.second = spells[1],spells[math.min(2,#spells)]
    if e.interactive then r.prompt = say(103027) .. (if #spells>1 then say(103028) else "") end
end

return {onFactionSetup=setup,onHeroLevel=api.at(590, teach)}
