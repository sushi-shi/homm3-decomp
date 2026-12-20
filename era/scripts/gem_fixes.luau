--!strict
-- GEM's inventory, adventure and battle fixes for single-player games.
-- Turn the old executable patches into rules local to this scenario.
local api=require("./api")
local ids=require("./ids")
local c=ids.creature

local function rules(e:api.ClassicRules,r:api.ClassicRulesResult)
    r.equipment,r.oneNotice,r.ownerCheck=true,true,true
    r.limit=if e.generated then 74 else 0
    r.clearDefense,r.shipCombat,r.largeText,r.overflow=true,true,true,true
    -- The native UI has three combat speeds and four adventure speeds.
    r.speed,r.solo=2,4
    r.commanderMelee,r.foreignTown,r.swapBounds,r.skipTactics=true,true,true,true
    r.corruptQuantity,r.minimumQuantity=4095,1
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

local function spells(e:api.TacticalSpell,r:api.TacticalSpellResult)
    if not e.known or not e.valid or e.fire<=1 or e.mana<=e.cost then return end
    local s=ids.spell
    if e.spell==s.fireball or e.spell==s.inferno or e.spell==s.meteorShower then
        r.berserk=e.roll==0
    end
end

-- ERM uses zero-based map 2. Scenario numbers in the game API start at 1.
local function goal(e:api.DwellingGoal,r:api.DwellingGoalResult)
    if string.lower(e.campaign)=="good1.h3c" and e.scenario==3 then
        r.kind,r.subtype,r.personal=ids.object.creatureGenerator1,25,true
    end
end
local function border(e:api.KeymasterHint,r:api.KeymasterHintResult)
    r.text=if e.visited then "Keymaster's Tent visited" else "Keymaster's Tent not visited"
end
local function guild(e:api.GuildRestoration,r:api.GuildRestorationResult)
    if not e.generated then return end
    if e.faction==ids.town.castle then r.level=4
    elseif e.faction==ids.town.stronghold or e.faction==ids.town.fortress then r.level=3
    else r.level=5 end
end
local function reorder(e:api.Reorder,r:api.ReorderResult)
    if api.profile.wog_list_reordering or e.selected<=e.first then return end
    if e.alt then r.swapWith=0 elseif e.shift then r.swapWith=e.first end
end

return {onClassicRules=rules,onArtifactWork=artifact,onTacticalSpell=spells,
    onDwellingGoal=goal,onKeymasterHint=border,onGuildRestoration=guild,onReorder=reorder}
