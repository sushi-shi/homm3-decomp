--!strict
local E = require("../api/events")
local G = require("../api/game")

local function commanders(): boolean
    return G.enabled("commanders") or G.enabled("hire_commanders") or G.enabled("commander_class")
        or G.enabled("enhanced_commanders") or G.enabled("officers")
end

local function hero(e: E.CampaignHero, r: E.CampaignHeroResult)
    -- A hero reserved for a later chapter can still be waiting for an owner.
    local arriving = e.actor.arriving
    if arriving and e.actor.owner < 0 then return end
    r.primary = G.enabled("custom_primary") and not G.enabled("third_class")
    r.scholar = G.enabled("experience_exchange")
    r.mastery = (G.provider("careers") ~= nil)
    r.commander = commanders()
    r.reborn = not arriving and (G.enabled("mortal_heroes") or G.enabled("bounty_hunting"))
    local hench = e.hench
    r.henchman = hench.campaign
    r.banner = hench.campaign and hench.enhanced and hench.banners and (arriving or hench.free)
        and e.banner >= 1 and e.banner <= 9
end

local function equipment(e: E.CampaignEquipment, r: E.CampaignEquipmentResult)
    if e.actor.arriving and e.actor.owner < 0 then return end
    -- Extra copies travel only if the original machine survived the chapter's filter.
    r.upgrades = e.levels
    for i = 0, #e.worn - 1 do
        r.copies[i] = e.numbers and e.worn[i] and (not e.actor.arriving or (e.retained[i] and e.equipped[i]))
    end
end

return table.freeze({hero = hero, equipment = equipment})
