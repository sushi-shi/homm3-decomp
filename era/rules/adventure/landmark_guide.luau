--!strict
local E = require("../api/events")
local T = require("../api/text")
local Site = require("./landmark_sites")

local id = Site.id
type Caption = {read name: () -> string, read hint: () -> string}
local captions: {read [number]: Caption} = {
    [id.merchant] = T.junk_merchant,
    [id.market] = T.market_of_time,
}

local function describe(e: E.Landmark, r: E.LandmarkResult)
    if not Site.owns(e.id) then return end
    local site = captions[e.id]
    r.name = site.name()
    r.hint = site.hint()
    if e.id == id.market then r.attach = "marketOfTime" end
    r.filterSpells = e.id == id.merchant
end

-- Map popups and computer priorities must agree about which visits are spent.
local function inspect(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local view = e.landmark
    local site = view.site
    if not Site.owns(site) then return end
    if e.purpose ~= "value" and e.purpose ~= "hint" and e.purpose ~= "popup" then return end
    local value = 0
    if site == id.merchant and view.backpack > 0 then value = 250 end

    r.handled = true
    if e.purpose == "value" then
        r.value = value
    else
        local caption = captions[site]
        r.hint = caption.name() .. "\n\n" .. caption.hint()
    end
end

return table.freeze({describe = describe, inspect = inspect})
