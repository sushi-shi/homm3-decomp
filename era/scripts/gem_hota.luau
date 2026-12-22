--!strict
-- Dungeon Mana Vortex and hero battle sprites from gem_hota.pac.
local api=require("./api")
local funcs=require("./gem_functions")
local names={
    {"CH00","CH01b","CH02","CH03b","CH04b","CH05","CH06","CH07b","CH08","CH09b","CH010","CH011b","CH013","CH013b","CH014","CH015","CH16","CH17"},
    {"CH00b","CH01","CH02b","CH03","CH04","CH05b","CH06b","CH07","CH08b","CH09","CH010b","CH11","CH012","CH012b","CH014","CH015","CH16b","CH17b"},
}
local function portrait(e:api.CombatPortrait,r:api.CombatPortraitResult)
    if e.profession>=0 and e.profession<18 then
        r.sprite=names[if e.female then 2 else 1][e.profession+1]..".def"
    end
end
local function vortex(e:api.ManaVortex,r:api.ManaVortexResult)
    if not e.activate then
        if e.human or not e.owned then r.action="block" end
        return
    end
    r.action="block"
    local amount=math.clamp(funcs.add(e.maximum,e.maximum),0,32767)
    if not e.present then
        r.text="Only garrison or visiting heroes may use the Mana Vortex."
    elseif not e.available then
        r.text="The Mana Vortex has already been used this week."
    elseif e.mana>=amount then
        r.text=e.name.." already has at least twice the normal spell points."
    else
        r.action="confirm"
        r.mana=amount
        r.text="Use the Mana Vortex to raise "..e.name.."'s spell points to "..tostring(amount).."?"
    end
end
return {onCombatPortrait=portrait,onManaVortex=vortex}
