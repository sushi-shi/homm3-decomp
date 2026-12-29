--!strict
-- WoG Scripts 240. Order all active banners, store or recall per-slot orders.
local api = require("./api")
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
return { onBannerOrders = order }
