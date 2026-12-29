--!strict
local E = require("../api/events")

local function hero(e: E.CampaignHero, r: E.CampaignHeroResult)
    -- A hero reserved for a later chapter can still be waiting for an owner.
    local arriving = e.actor.arriving
    if arriving and e.actor.owner < 0 then return end
    local hench = e.hench
    r.henchman = hench.campaign
    r.banner = hench.campaign and hench.enhanced and hench.banners and (arriving or hench.free)
        and e.banner >= 1 and e.banner <= 9
end

return table.freeze({hero = hero})
