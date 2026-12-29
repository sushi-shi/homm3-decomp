--!strict
--@script 51
--@option 27
-- WoG 27. A spellbook found on the map holds spells. Luck and Wisdom raise the highest tier.
local api = require("./api")
local ids = require("./ids")
local draw = require("./framework").draw
local say = require("./text_wog_51").say
local wog = require("./wog")

-- The places of the names in the texts, by tier.
type Values = {[string]: string | number}
local places: {{string}} = {{"Z3","Z2","Z1"}, {"Z6","Z5","Z4"}, {"Z8","Z7"}, {"Z-1","Z9"}, {"Z-2"}}

local function loot(e: api.AdventureUse, r: api.AdventureUseResult)
    if e.goods.kind ~= "artifact" or e.goods.artifact ~= ids.artifact.spellBook then return end
    local site = e.offer.visit
    local catalog = e.catalog
    r.mode = "give"
    r.options[0].id = 1
    local change = r.options[0].change
    change.mark, change.unique = "pickup", true
    local _, roll = draw(wog.seed(e.seed,site.x,site.y,site.z),0,9)
    local rank = math.clamp(roll + e.luck + e.offer.wisdom*2 - 6, 0, 9)
    local top = if rank == 9 then 5 elseif rank > 6 then 4 elseif rank > 3 then 3 else 2
    local values: Values = {["Z-1"]="", ["Z-2"]=""}
    for i = 1,9 do values["Z" .. i] = "" end
    for tier = top,1,-1 do
        for _, place in places[tier] do
            local id = wog.spell(function(id)
                return catalog.levels[id] == tier and catalog.allowed[id] and not change.learn[id]
            end)
            if id < 0 then break end
            change.learn[id] = true
            if site.human then values[place] = catalog.names[id] end
        end
    end
    if site.human then
        r.text = say(126998 + top, values)
        r.pictures[0].kind, r.pictures[0].id = 8, e.goods.artifact
    end
end
return {onAdventureUse=api.at(51, loot)}
