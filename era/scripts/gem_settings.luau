--!strict
--@setting 511
--@option always
-- Window 505, the settings of the Game Enhancement Mod (gem_settings.erm). It
-- opens from the system options. Research initializes the queues at map
-- start. The other preferences can also change during play.
local api=require("./api")
local w=require("./window")
local core=require("./gem_core")
local say=require("./text_gem_gem_settings").say
local names={
    "gem_town_upgrade","gem_spellResearch","gem_control_units","gem_ignore_siege_weapon",
    "gem_allyHeroScreen","gem_enemyHeroScreen","gem_artifact_hints_primary_skills",
    "gem_artifact_hints_combinations","gem_adventureMapObjectHints",
}
-- The button is in the list of ERA_SystemOptionsExtension.
local function buttons(e:api.ScreenControls,r:api.ScreenControlsResult)
    core.marks(e,r)
    if e.screen~="options" then return end
    local one=r.items[r.count]
    one.name,one.caption,one.help="gem.settings.dlg",say("gem.settings.dlg.name"),say("gem.settings.dlg.hint")
    r.count+=1
end
local function screen(e:api.ScreenCommand,r:api.ScreenCommandResult)
    core.spellKey(e,r)
    if e.screen == "options" and e.button == "gem.settings.dlg" and e.device == "left" and not e.down then
        r.action, r.panel = "panel", "enhancements"
    end
end
local function researchState(current:number):string
    if current==1 then return api.translated("gem.settings.research.on",true) or "Spell Research is enabled on this map." end
    return api.translated("gem.settings.research.off",true) or "Spell Research is disabled on this map."
end
local function window(e:api.Window,r:api.WindowResult)
    if e.window~="enhancements" then return end
    if e.action=="open" then
        w.owner(r,e.player)
        w.hotkey(r,30722,1)
        w.text(r,0,say("gem.settings.dlg.title"))
        for i,name in names do
            local hint=say("gem.settings."..name..".hint")
            local title=say("gem.settings."..name..".name")
            if name=="gem_spellResearch" then
                title=title.." "..(api.translated("gem.settings.research.next",true) or "(next map)")
                hint=researchState(r.values[9])
            end
            w.frame(r,i,r.values[i-1])
            w.hint(r,i,hint)
            w.text(r,10+i,title)
            w.hint(r,10+i,hint)
        end
        w.visible(r,10,false)
        w.visible(r,20,false)
    elseif e.action=="release" then
        if e.item==30722 then r.close="accept" end
    elseif e.action=="press" or e.action=="right" then
        local i=if e.item>10 then e.item-10 else e.item
        if e.item<1 or not names[i] then return end
        if e.action=="right" then
            local text=say("gem.settings."..names[i]..".rmc")
            if names[i]=="gem_spellResearch" then text..="\n\n"..researchState(r.values[9]) end
            w.popup(r,text)
        else
            w.click(r)
            r.values[i-1]=1-r.values[i-1]
            w.frame(r,i,r.values[i-1])
        end
    end
end
-- The file wins, except for what was changed in the launcher since.
local function store(e:api.EnhancementStore,r:api.EnhancementStoreResult)
    local own=core.options(-1)
    local changed=if e.launcher>=0 then bit32.bxor(own,e.launcher) else 0
    r.defaults=if e.stored<0 then own else bit32.bxor(e.stored,bit32.band(bit32.bxor(e.stored,own),changed))
    r.options=if e.research<0 then r.defaults else bit32.replace(r.defaults,e.research,1)
    r.launcher=own
end
return {onScreenControls=buttons,onScreenCommand=screen,onScreenHint=core.spellHint,onWindow=window,onEnhancementStore=store}
