--!strict
--@script 240
--@option everywhere 240
-- WoG Scripts 240. Order all active banners, store or recall per-slot orders.
local api = require("./api")
local say = require("./text_wog_240").say

local options = {"hp", "attack", "defence", "damage", "speed", "experience", "reduce", "block",
    "retaliation", "store", "restore"}

local function menu(e: api.BannerMenu, r: api.BannerMenuResult)
    r.title = say(if e.equipped then "wog.240.title" else "wog.240.none", {name = e.hero})
    for i, option in options do
        r.options[i - 1] = say("wog.240." .. option, {name = e.hero})
    end
    r.options[11] = say("era.buttons.cancel")
end

local function order(e: api.BannerOrders, r: api.BannerOrdersResult)
    r.remember = e.action == 9
    for slot = 0, 6 do
        local current = e.equipped[slot]
        if current == -1 or e.action == 9 then
            r.options[slot] = current
        elseif e.action == 10 then
            r.options[slot] = e.saved[slot]
        else
            r.options[slot] = e.action
        end
    end
end
return { onBannerMenu = api.at(240, menu), onBannerOrders = api.at(240, order) }
