--!strict
--@library
-- GEM's switches are profile defaults. A saved map can override them.
-- The game sends screen and battle events directly to subscribed modules.
local api=require("./api")
local flag=table.freeze({
    upgrade=1,research=2,controlled=4,skipSiege=8,ally=16,enemy=32,
    skills=64,parts=128,adventure=256,
})
local function options(value:number):number
    return if value>=0 then value else bit32.band(api.profile.gem_settings or 511,511)
end
local function enabled(value:number,mask:number):boolean
    return bit32.btest(options(value),mask)
end
-- BattleSpellsPanel.dll has ten slots shared by the player's heroes.
-- GEM settings owns them when both modules are installed.
local function marks(e:api.ScreenControls,r:api.ScreenControlsResult)
    if e.screen=="battleMargin" and e.width>=60 and e.height>=600 then r.spellBar=true end
end

local function spellKey(e:api.ScreenCommand,r:api.ScreenCommandResult)
    if e.screen~="battleMargin" or e.role~="markedSpell" or not e.localSide or e.slot<0 or e.slot>=10 then return end
    if e.device=="keyboard" then
        if e.down and e.key=="digit" and e.digit==(e.slot+1)%10 and e.spell>=0 and
            not e.tactics and (not e.cast or e.unlimited) then
            r.action="cast"
        end
    elseif e.device=="right" and e.down and e.spell>=0 then
        r.action="inspect"
    elseif e.device=="left" and not e.down then
        r.action=if e.ctrl then "clear" else "assign"
    end
end

local function spellHint(e:api.ScreenHint,r:api.ScreenHintResult)
    if e.kind=="markedSpell" and e.screen=="battleMargin" and e.slot>=0 and e.slot<10 then
        r.message=string.format("{%d:} %s",(e.slot+1)%10,e.name)
    end
end

return table.freeze({options=options,enabled=enabled,flag=flag,
    marks=marks,spellKey=spellKey,spellHint=spellHint})
