--!strict
--@option always
-- GEM's inventory, adventure and battle fixes for single-player games.
-- Turn the old executable patches into rules local to this scenario.
local api=require("./api")
local panel=require("./gem_core")
local ids=require("./ids")
local engine=require("./wog_engine")
local distance=require("./ai_sight").distance
local say=require("./text_gem_gem_fixes").say
local c=ids.creature

-- The plugin accepts a nonzero signed decimal. JSON booleans reach
-- this reader as "1" or "0". Missing or malformed values default off.
local function buildingHints():boolean
    local text=api.translated("gem_plugin.modules.building_hints",true)
    if not text or not string.match(text,"^%s*[+-]?%d+%s*$") then return false end
    local value=tonumber(text)
    return value~=nil and value~=0 and value>=-2147483648 and value<=2147483647
end

local function scenario(e:api.Scenario,result:api.ScenarioResult)
    -- Lines 458-464: the computer looks far again after a saved game was loaded.
    distance(result, result.searchDistance)
    -- ERM uses zero-based map 2. Scenario numbers in the game API start at 1.
    if string.lower(e.campaign)=="good1.h3c" and e.scenario==3 then
        local goal=result.dwellingGoal
        goal.kind,goal.subtype,goal.personal=ids.object.creatureGenerator1,25,true
    end

    local r=result.classic
    r.equipment,r.oneNotice,r.ownerCheck=true,true,true
    r.limit=if e.generated then 74 else 0
    r.clearDefense,r.shipCombat,r.overflow=true,true,true
    -- Ten combat speeds: the script reads the highest one from the game's code (0x50B558), where
    -- the plugin ERA_SystemOptionsExtension.era has put 9. A replay of the other players' turns
    -- is one step slower than the fastest walk.
    r.speed,r.replay=9,3
    -- Cheat codes also work in a hot seat game, unless WoG's option 903 forbids them.
    r.cheats=not engine.on(engine.option.noCheats)
    r.commanderMelee,r.foreignTown,r.swapBounds,r.skipTactics=true,true,true,true
    -- The mod's plugin ArchBugFixes.era.
    r.archRepairs,r.buildingHints=true,buildingHints()
    -- DimensionDoorFix.dll skips all three costs on a land/water mismatch.
    r.freeBlockedDoor=true
    r.corruptQuantity,r.minimumQuantity=4095,1
    if not api.profile.wog_war_machines_3 then r.warMachinePrice=1 end

    -- Replace the two WoG defaults and count the same auras on the
    -- adventure map and in battle. Do not award the old combat bonus too.
    r.replaceOmens=true
    local a=r.auras
    a[0].unit,a[0].kind,a[0].amount=c.supremeArchangel,"morale",2
    a[1].unit,a[1].kind,a[1].amount=c.hellBaron,"enemyLuck",2
    a[2].unit,a[2].kind,a[2].amount=c.bloodDragon,"enemyMorale",2
    a[3].unit,a[3].kind,a[3].amount=c.dracolich,"enemyMorale",1
    a[4].unit,a[4].kind,a[4].amount=c.ghostBehemoth,"luck",2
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
    if not e.known or not e.valid or e.fire<=1 then return end
    local s=ids.spell
    if e.spell==s.fireball or e.spell==s.inferno or e.spell==s.meteorShower then
        -- BG0 precedes the debit. The AI can spend its last point on Berserk.
        if e.mana>=e.price then r.berserk=api.draw(0,1)==0 end
    end
end

local function border(e:api.KeymasterHint,r:api.KeymasterHintResult)
    r.text=say(if e.visited then "gem.map.keymastersTent1" else "gem.map.keymastersTent0")
end
local function guild(e:api.GuildRestoration,r:api.GuildRestorationResult)
    if not e.generated then return end
    if e.faction==ids.town.castle then r.level=4
    elseif e.faction==ids.town.stronghold or e.faction==ids.town.fortress then r.level=3
    else r.level=5 end
end

-- Lines 1110-1114 look for wog scripts.pac even if option 244 is off.
-- In a custom profile any WoG Scripts module supplies that mod. Commanders
-- and the hard-coded options belong to the WoG engine itself.
local hasWoGScripts=api.profile.wogify~=nil
for name in api.profile do
    if string.sub(name,1,4)=="wog_" and name~="wog_options" and name~="wog_commanders" then
        hasWoGScripts=true
        break
    end
end
local function reorder(e:api.Reorder,r:api.ReorderResult)
    if hasWoGScripts or e.selected<=e.first then return end
    if e.alt then r.action="swap" elseif e.shift then r.action="first" end
end

-- Advanced Classes overrides the GEM plug-in that removes theoretical AI battles.
local function route(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage == "route" and not (e.leftHuman or e.rightHuman or e.tutorial)
        and api.profile.advanced_classes == nil then r.route = "play" end
end

local function controls(e:api.ScreenControls,r:api.ScreenControlsResult)
    if api.profile.gem_settings==nil then panel.marks(e,r) end
end
local function command(e:api.ScreenCommand,r:api.ScreenCommandResult)
    if api.profile.gem_settings==nil then panel.spellKey(e,r) end
end
local function hint(e:api.ScreenHint,r:api.ScreenHintResult)
    if api.profile.gem_settings==nil then panel.spellHint(e,r) end
end

return {onScreenControls=controls,onScreenCommand=command,onScreenHint=hint,
    onBattlePrepare=api.at(460, route),onScenario=scenario,onArtifactWork=artifact,onTacticalSpell=spells,
    onKeymasterHint=border,onGuildRestoration=guild,onReorder=reorder}
