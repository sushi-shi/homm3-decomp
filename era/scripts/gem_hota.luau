--!strict
--@option always
-- Dungeon Mana Vortex and hero battle sprites from gem_hota.pac.
local api=require("./api")
local say=require("./text_gem_gem_hota").say
local town=require("./ids").town
local names={
    {"CH00","CH01b","CH02","CH03b","CH04b","CH05","CH06","CH07b","CH08","CH09b","CH010","CH011b","CH013","CH013b","CH014","CH015","CH16","CH17"},
    {"CH00b","CH01","CH02b","CH03","CH04","CH05b","CH06b","CH07","CH08b","CH09","CH010b","CH11","CH012","CH012b","CH014","CH015","CH16b","CH17b"},
}
local function portrait(e:api.CombatPortrait,r:api.CombatPortraitResult)
    if e.profession>=0 and e.profession<18 then
        r.sprite=names[if e.female then 2 else 1][e.profession+1]..".def"
    end
end
-- gem_hota.erm 91-153. Only a click uses the vortex, for a hero of the player
-- whose turn it is. An empty town of an ally keeps the window of the game.
local function vortex(e:api.ManaVortex,r:api.ManaVortexResult)
    if e.popup then
        r.text=say("gem.hota.manaVortexDesc")
        return
    elseif not e.activate then
        if e.human or not e.owned then r.action="block" end
        return
    end
    if not e.present then
        if not e.owned then return end
        r.text=say("gem.hota.manaVortex0")
    elseif not e.available then
        r.text=say("gem.hota.manaVortex2")
    elseif e.mana>=2*e.maximum then
        r.text=say("gem.hota.manaVortex3",{hero=e.name})
    else
        r.action,r.mana="confirm",math.min(2*e.maximum,32767)
        r.text=say("gem.hota.manaVortex1",{hero=e.name})
        return
    end
    r.action="block"
end
-- 66. The town's own text about the building.
local function describe(e:api.Description,r:api.DescriptionResult)
    if e.kind=="building" and e.id==town.dungeon and e.subject==21 then r.text=say("gem.hota.manaVortexDesc") end
end
return {onCombatPortrait=portrait,onManaVortex=vortex,onDescription=describe}
