--!strict
-- GEM's inventory, adventure and battle fixes for single-player games.
-- Turn the old executable patches into rules local to this scenario.
local api=require("./api")
local c=require("./ids").creature

local function rules(e:api.ClassicRules,r:api.ClassicRulesResult)
    r.equipment,r.oneNotice,r.ownerCheck=true,true,true
    r.limit=if e.generated then 74 else 0
    r.clearDefense,r.shipCombat,r.largeText,r.overflow=true,true,true,true
    r.speed,r.solo=2,9
    if not api.profile.wog_war_machines_3 then r.warMachinePrice=1 end
    r.morale[c.supremeArchangel]=1
    r.enemyMorale[c.bloodDragon]=2
    r.enemyMorale[c.dracolich]=1
    r.enemyLuck[c.hellBaron]=2
    r.luck[c.ghostBehemoth]=2
end

-- Preserve the exact piece clicked. For duplicate components prefer the
-- same inventory as the click, and use the other inventory as fallback.
local function artifact(e:api.ArtifactWork,r:api.ArtifactWorkResult)
    r.packFirst=e.slot>=19
    if e.split then
        r.selected[e.slot]=true
        r.complete=e.items[e.slot]==e.product
        return
    end
    local chosen:{[number]:number}={}
    for i=0,82 do
        local item=e.items[i]
        if item>=0 and e.parts[item] then
            local prior=chosen[item]
            if prior==nil or i==e.slot or (prior~=e.slot and (prior>=19)~=r.packFirst and (i>=19)==r.packFirst) then
                chosen[item]=i
            end
        end
    end
    for part=0,170 do
        if not e.parts[part] then continue end
        local index=chosen[part]
        if index==nil then return end
        r.selected[index]=true
    end
    r.complete=r.selected[e.slot]
end

return {onClassicRules=rules,onArtifactWork=artifact}
