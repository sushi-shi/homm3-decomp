--!strict
--@setting 4
--@script 27
--@option 51 253[6]=1
-- WoG 51. Option 253 permits a six-skill cap.
local api = require("./api")
local c = require("./commander")
local say = require("./text_wog_27").say
local extra = {41,49,-1,43,-1,46,58,51,-1}

local function rules(e: api.CommanderRules, r: api.CommanderRulesResult, limit: number)
    r.enhanced = true
    r.initialAbilities = c.initialAbilities(e.faction)
    if limit==6 then r.limit=6 end
end

-- WoG 27:346. The stone becomes subtype 6 even if every skill is learned.
local chest = require("./ids").object.treasureChest
local function stone(e: api.AdventureUse, r: api.AdventureUseResult)
    local site, n = e.offer.visit, e.companion
    local stone = site.subtype
    if site.object ~= chest or stone < 7 or stone > 10 or
       n.status ~= "alive" or not n.enhanced then return end
    local option = r.options[0]
    r.mode, r.pick, option.id, option.change.mark = "give", 1, 1, "spentStone"
    local name = n.name
    if stone == 7 then
        local unlearned: {number} = {}
        for id=0,14 do if not c.has(n.abilities,id) then table.insert(unlearned,id) end end
        if #unlearned==0 then
            r.text = say("wog.51.gem.fail",{name=name})
            return
        end
        local ability = unlearned[api.draw(1,#unlearned)]
        option.change.training, option.change.trait = "ability", ability
        r.text = say("wog.51.gem.7",{name=name,skillName=say("wog.51.ability." .. tostring(ability)),skillIcon=ability*2+72})
    else
        local options = {{0,3},{1,2},{4,5}}
        local pair = options[stone-7]
        local a,b = n.skills[pair[1]],n.skills[pair[2]]
        local id = if a<b then pair[1] else pair[2]
        if a==b and a<5 then id = if api.draw(0,99)<=49 then pair[2] else pair[1] end
        local known = 0
        for i=0,5 do if n.skills[i]>0 then known += 1 end end
        if n.skills[id] >= 5 or (n.skills[id]==0 and known>=n.limit) then
            r.text = say("wog.51.gem.fail",{name=name})
            return
        end
        option.change.training, option.change.trait = "rank", id
        r.text = say("wog.51.gem." .. tostring(stone),{name=name})
            .. say("wog.51.gem.bonus",{skillName=say("wog.51.skill." .. tostring(id)),skillIcon=id*6+n.skills[id]+1})
    end
end

local function stats(e: api.CommanderStats,r: api.CommanderStatsResult)
    local f = e.npc.faction
    -- Line 308 changes Precision to Prayer at setup (0x76C39B).
    -- An Astral Spirit chooses its summon on its turn. The neutral
    -- spell filter accounts for this before the first roll.
    if f == 2 then r.spell = 48 end
    r.additional = extra[f+1]
end

return {onCommanderRules=rules,onAdventureUse=api.at(360,stone),onCommanderStats=api.at(390,stats)}
