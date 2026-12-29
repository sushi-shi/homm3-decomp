--!strict
--@builtin
-- The campaign owns the victory roster. A new chapter can activate a different
-- profile or assign the same hero to another player. Carry only the selected
-- parts of that hero's record. A disabled feature leaves its saved record dormant.
local api = require("./api")
local profile = api.profile

local function transfer(e: api.CampaignHero, r: api.CampaignHeroResult)
    -- Story heroes without a current owner can be reserved for a later chapter.
    if e.actor.arriving and e.actor.owner < 0 then return end
    r.primary = profile.es_custom_primary ~= nil
    r.scholar = profile.es_experience_exchange ~= nil
    r.mastery = profile.advanced_classes ~= nil
    r.commander = profile.wog_commanders ~= nil
    -- Specialty rolls are applied earlier, when the campaign reserves its heroes.
    r.reborn = not e.actor.arriving and (profile.es_mortal_heroes ~= nil or profile.es_bounty_hunting ~= nil)

    -- Only a free banner can travel. A new chapter that permits banners
    -- still accepts an earned choice even if it no longer offers free ones.
    local h = e.hench
    r.henchman = h.campaign
    r.banner = h.campaign and h.enhanced and h.banners and (e.actor.arriving or h.free)
        and e.banner >= 1 and e.banner <= 9
end

-- A level belongs to the hero, even when the last machine is lost.
-- Extra copies travel only with the first machine from the old chapter.
local function equipment(e: api.CampaignEquipment, r: api.CampaignEquipmentResult)
    if e.actor.arriving and e.actor.owner < 0 then return end
    r.upgrades = e.levels
    for i = 0, 2 do
        r.copies[i] = e.numbers and e.worn[i] and
            (not e.actor.arriving or (e.retained[i] and e.equipped[i]))
    end
end

return {onCampaignHero=transfer, onCampaignEquipment=equipment}
