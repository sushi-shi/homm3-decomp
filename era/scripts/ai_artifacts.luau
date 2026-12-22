--!strict
-- The game validates the slot, spell scroll, displaced gear and recipe
-- before it transfers any item. Values are compared for this hero only.
local api=require("./api")
local id=require("./ids")
local a,s,magic=id.artifact,id.skill,id.spell
local sets=require("./ai_combinations")
local function has(e:api.AIItem,which:number):boolean
    for i=0,18 do if e.worn[i]==which then return true end end
    return false
end

local function appraise(e:api.AIItem,r:api.AIItemResult)
    local item,price=e.id,math.max(0,e.cost)
    if (item<7 and item~=a.spellScroll) or (item>=63 and item<=65) then return end
    r.trade=true
    if e.combination>=0 or item==a.armageddonsBlade then
        r.worth,r.keep,r.priority=math.min(2147483647,price*5),true,sets.priority(e)
        return
    end
    r.keep=sets.valuable(e.piece)
    if (item~=a.warlordsBanner or e.copies>=8) then r.sale=price*2//5 end
    local night=e.phase=="night"
    local skills=e.skills
    if item>=109 and item<=117 then
        r.keep=true
        price=if night and not api.profile.es_backpack then price//5 else 0
    elseif item>=118 and item<=122 then
        r.keep=true
        price=if night and e.day%7==0 then price//15 else 0
    elseif item>=73 and item<=75 then
        r.keep=true
        if not night or e.refill==1 then price=0 elseif e.mana<e.maximum then price*=3 end
    elseif item>=54 and item<=56 then
        if skills[s.necromancy]==0 then price=0 end
    elseif item>=66 and item<=68 then
        if not api.profile.wog_artifact_boost then price=0 end
    elseif item>=57 and item<=59 then
        price=if skills[s.resistance]>0 then price*2 else price//2
    elseif item>=60 and item<=62 then
        price=if skills[s.archery]>0 then price*2 else 0
    elseif item==a.spellScroll then
        if e.knows then price=0
        elseif ((e.mod==magic.fly or e.mod==magic.dimensionDoor) and not has(e,a.tomeOfAirMagic)) or
            (e.mod==magic.townPortal and not has(e,a.tomeOfEarthMagic)) then
            price,r.keep=if e.phase=="morning" then 15000 else 0,true
        end
    elseif item==a.tomeOfFireMagic or item==a.tomeOfWaterMagic then price=5000
    elseif item==a.orbOfInhibition or item==a.recantersCloak then
        if has(e,a.armageddonsBlade) or skills[s.resistance]>0 or skills[s.sorcery]>0 then price=0 end
    elseif item==a.orbOfVulnerability then
        if not (has(e,a.armorOfTheDamned) and has(e,a.orbOfInhibition)) then price=0 end
    elseif item==a.orbOfDrivingRain and e.hero~=id.hero.adelaide then price=2000
    elseif item==a.orbOfTempestuousFire then
        if e.armageddon then price*=5 elseif not api.profile.es_remagic then price=2000 end
    elseif item==a.sphereOfPermanence then price=25000
    elseif item==a.badgeOfCourage and not has(e,a.orbOfInhibition) then price=26000
    elseif item==a.shacklesOfWar then price=0
    elseif item==a.vialOfDragonBlood then
        r.keep=true
        if not e.dragons then price=0 end
    elseif item==a.spiritOfOppression and skills[s.leadership]>0 then price=0
    elseif item==a.pendantOfCourage and skills[s.leadership]>0 then price//=skills[s.leadership]
    elseif item==a.pendantOfDispassion and not has(e,a.orbOfInhibition) and not has(e,a.badgeOfCourage) then price=20000
    elseif item==a.necklaceOfSwiftness then price=11000
    elseif item==a.necklaceOfOceanGuidance or item==a.bootsOfLevitation or item==a.seaCaptainsHat then price=0
    elseif item==a.ringOfTheWayfarer then price=5500
    elseif item==a.equestriansGloves or item==a.bootsOfSpeed then price,r.keep=if night then 90000 else 0,true
    elseif item==a.angelWings then
        r.keep=true
        if e.phase~="morning" then price=0 end
    elseif item==a.spellbindersHat or item==a.armorOfWonder or item==a.dragonScaleShield then price=6500
    elseif item==a.titansCuirass then price=7000
    elseif item==a.magicWand then price=-2 end
    r.worth=math.min(2147483647,price)
end
return {onAIItem=appraise}
