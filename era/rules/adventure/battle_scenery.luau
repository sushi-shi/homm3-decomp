--!strict
local E = require("../api/events")
local Site = require("./site_codes")

local ground: {[number]: string?} = {
    [1] = "Magi", [2] = "Curs", [3] = "Holy", [4] = "Evil",
    [5] = "Clov", [6] = "Luci", [7] = "Fier", [9] = "Clou",
}

local function backdrop(e: E.Battlefield, r: E.BattlefieldResult)
    if e.quick or e.siege or e.object == Site.town or e.terrain < 0 or e.terrain >= 9 then return end
    if e.terrain == 8 and e.opponent then return end
    local site = if e.opponent then Site.hero else e.object
    if site == Site.dragonCity then
        r.stem = "BnUt"
    elseif site == Site.bank then
        r.stem = "BnNg"
    elseif site == Site.sepulcher then
        r.stem = "BnCr"
    elseif site == Site.mine and e.subtype == 7 then
        r.stem = "GrMn"
    else
        r.stem = ground[e.magic] or ("Gr" .. tostring(e.terrain))
    end
end

local function variant(e: E.Backdrop, r: E.BackdropResult)
    if e.variants > 0 then r.index = e.tile % e.variants end
end

return table.freeze({ backdrop = backdrop, variant = variant })
