--!strict
--@option always
-- Ameranth's huAI_GetArtiValueForHero. The game compares these values and
-- moves the items in the order of the original functions.
local api=require("./api")
local id=require("./ids")
local a,s,magic=id.artifact,id.skill,id.spell
local function has(e:api.AIItem,which:number):boolean
    for i=0,18 do if e.worn[i]==which then return true end end
    return false
end

-- worth, and whether the item is kept for another time of the day
local function value(e:api.AIItem):(number,boolean)
    local item,price=e.id,e.cost
    local skills=e.skills
    if e.combination>=0 or item==a.armageddonsBlade then return price*5,false end
    if e.equipped>1 then return 0,false end
    if item>=109 and item<=117 then
        -- Option 726 is ReMagic. The original takes it for Backpack Artifacts.
        return if e.night and not api.profile.es_remagic then price//5 else 0,true
    elseif item>=118 and item<=122 then
        return if e.night and e.day%7==0 then price//15 else 0,true
    elseif item>=73 and item<=75 then
        if not e.night or e.refill==1 then return 0,true end
        return if e.mana<e.maximum then price*3 else price,true
    elseif item>=54 and item<=56 then return if skills[s.necromancy]==0 then 0 else price,false
    elseif item>=63 and item<=65 then return 0,false
    elseif item>=66 and item<=68 then return if api.profile.wog_artifact_boost then price else 0,false
    elseif item>=57 and item<=59 then return if skills[s.resistance]>0 then price*2 else price//2,false
    elseif item>=60 and item<=62 then return if skills[s.archery]>0 then price*2 else 0,false
    elseif item==a.spellScroll then
        if e.knows then return 0,false end
        if ((e.mod==magic.fly or e.mod==magic.dimensionDoor) and not has(e,a.tomeOfAirMagic)) or
            (e.mod==magic.townPortal and not has(e,a.tomeOfEarthMagic)) then
            return if e.night or e.battle then 0 else 15000,true
        end
        return price,false
    elseif item==a.tomeOfFireMagic or item==a.tomeOfWaterMagic then return 5000,false
    elseif item==a.orbOfInhibition or item==a.recantersCloak then
        local useless=has(e,a.armageddonsBlade) or skills[s.resistance]>0 or skills[s.sorcery]>0
        return if useless then 0 else price,false
    elseif item==a.orbOfVulnerability then
        return if has(e,a.armorOfTheDamned) and has(e,a.orbOfInhibition) then price else 0,false
    elseif item==a.orbOfDrivingRain then return if e.hero~=id.hero.adelaide then 2000 else price,false
    elseif item==a.orbOfTempestuousFire then
        if e.armageddon then return price*5,false end
        return if api.profile.es_remagic then price else 2000,false
    elseif item==a.sphereOfPermanence then return 25000,false
    elseif item==a.badgeOfCourage then return if has(e,a.orbOfInhibition) then price else 26000,false
    elseif item==a.shacklesOfWar then return 0,false
    elseif item==a.vialOfDragonBlood then return if e.dragons then price else 0,true
    elseif item==a.spiritOfOppression then return if skills[s.leadership]>0 then 0 else price,false
    elseif item==a.pendantOfCourage then return price//math.max(1,skills[s.leadership]),false
    elseif item==a.pendantOfDispassion then
        return if has(e,a.orbOfInhibition) or has(e,a.badgeOfCourage) then price else 20000,false
    elseif item==a.necklaceOfSwiftness then return 11000,false
    elseif item==a.necklaceOfOceanGuidance or item==a.bootsOfLevitation or item==a.seaCaptainsHat then
        return 0,false
    elseif item==a.ringOfTheWayfarer then return 5500,false
    elseif item==a.equestriansGloves or item==a.bootsOfSpeed then
        return if e.night and not e.battle then 90000 else 0,true
    elseif item==a.angelWings then return if e.night or e.battle then 0 else price,true
    elseif item==a.spellbindersHat or item==a.armorOfWonder or item==a.dragonScaleShield then return 6500,false
    elseif item==a.titansCuirass then return 7000,false
    elseif item==a.magicWand then return -2,false end
    return price,false
end

local function appraise(e:api.AIItem,r:api.AIItemResult)
    local worth,swap=value(e)
    r.worth,r.swap=math.min(2147483647,worth),swap
    -- The parts of Elixir of Life, Statue of Legion and Wizard's Well are
    -- not collected for the set.
    r.collect=e.piece>=0 and e.piece~=6 and e.piece~=7 and e.piece~=10
end
return {onAIItem=appraise}
