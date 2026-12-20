--!strict
--@setting 511
-- Press the tilde key on the adventure map for this save's overrides.
local api=require("./api")
local keys=require("./keys")
local core=require("./gem_core")
local names={
    "Town upgrades","Spell research","Controlled orders","Ignore siege weapons",
    "Allied hero screen","Enemy hero screen","Artifact skill bonuses",
    "Combination parts","Adventure hints",
}
local help={
    "Use A and a mouse click in town to upgrade troops. Open the town menu with the tilde key.",
    "Replace a spell from a Mage Guild by researching alternatives. Requires the spell research module.",
    "End the order to wait or defend when the opponent acts. Switch this off to continue with the next allied stack.",
    "Omit siege machines when carrying out orders to wait or defend.",
    "Right-click an allied hero in combat to inspect the hero screen.",
    "Right-click the opponent's hero in combat to inspect the hero screen.",
    "Include primary skill modifiers in artifact information.",
    "Include the components required for a combination artifact.",
    "Include additional information for adventure map objects.",
}
local function screen(e:api.ScreenInput,r:api.ScreenInputResult)
    if e.screen=="adventure" and e.device=="keyboard" and e.key==keys.TILDE and e.down then
        r.action="enhancements"
        r.consume=true
    end
end
local function menu(e:api.EnhancementMenu,r:api.EnhancementMenuResult)
    local page=e.page
    local mask=core.options(e.options)
    if e.choice==6 then page=1-page
    elseif e.choice==7 then r.apply=true
    elseif e.choice>=0 and e.choice+5*page<9 and e.choice<5 then
        mask=bit32.bxor(mask,2^(e.choice+5*page))
    end
    if e.page==1 and e.choice==4 then mask=core.options(-1) end
    if e.choice==5 then mask=511 end
    r.options,r.page=mask,page
    r.title="{Game Enhancement Mod}   "..tostring(page+1).."/2\nRight-click for details. Escape discards changes."
    for i=0,4 do
        local n=5*page+i
        if n<9 then
            r.items[i]=(if bit32.btest(mask,2^n) then "[+] " else "[-] ")..names[n+1]
            r.details[i]=help[n+1]
        else
            r.items[i]="Use profile defaults"
            r.details[i]="Restore the launcher's settings for this map."
        end
    end
    r.items[5]="Enable all"
    r.items[6]=if page==0 then "More settings" else "Back"
    r.items[7]="Apply"
end
return {onScreenInput=screen,onEnhancementMenu=menu}
