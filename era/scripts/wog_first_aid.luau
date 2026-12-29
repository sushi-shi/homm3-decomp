--!strict
--@script 30
--@option 204
-- WoG 204. After a battle the tent revives creatures of the first stack, counted from a
-- random slot, that has losses and creatures the healing can pay for.
local api = require("./api")
local say = require("./text_wog_30").say
local carts = require("./wog_supply_cart")

local function rescue(e: api.FieldRescue, r: api.FieldRescueResult)
    local health = (api.draw(0, 49)+1+e.level) * (1+e.rank+(if e.ammo then 1 else 0))
    local first = api.draw(0, 6)
    for j = 0, 6 do
        local i = (j+first) % 7
        if e.losses[i] > 0 and e.health[i] > 0 and health >= e.health[i] then
            r.slot = i
            r.count = math.min(health//e.health[i], e.losses[i])
            r.notice = if r.count == 1 then say(148007, {Z1=e.hero})
                else say(148008, {Z1=e.hero, Y5=r.count})
            return
        end
    end
end

return {onFieldRescue=rescue, onDescription=carts.tent}
