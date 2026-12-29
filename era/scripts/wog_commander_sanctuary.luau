--!strict
--@script 2
--@option 76
-- WoG 76. The sanctuary revives a computer player's Commander for free. A
-- person is asked for two crystals or gems, and gets the help without them too.
local api = require("./api")
local say = require("./text_wog_2").say

local sanctuary = require("./ids").object.sanctuary
local function visit(e: api.AdventureUse, r: api.AdventureUseResult)
    local site = e.offer.visit
    if site.object ~= sanctuary or e.companion.status ~= "dead" then return end
    local yes, no = r.options[0], r.options[1]
    yes.id, yes.change.training, r.pick = 1, "revive", 1
    if not site.human then
        r.mode = "give"
        return
    end
    local price = 4+api.draw(0,1)
    local portrait = 174+e.companion.faction
    r.mode, r.text = "confirm", say("176000")
    r.pictures[0].kind, r.pictures[0].id = 21, 65536+portrait
    r.pictures[1].kind, r.pictures[1].id = price, 2
    no.id, no.denied = 2, say("176001")
    no.receipt.kind, no.receipt.id = 21, portrait
    yes.receipt.kind, yes.receipt.id = 21, portrait
    if site.wallet.resources[price] < 2 then
        yes.after = say("176002")
    else
        yes.change.payment.change[price] = -2
        yes.after = say("176003")
    end
end
return {onAdventureUse=api.at(350,visit)}
