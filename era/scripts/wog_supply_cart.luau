--!strict
--@library
-- WoG 201 and 204 give the war machines new texts. Either one renames the Ammo Cart.
local api = require("./api")
local say = require("./text_wog_30").say
local tent, ballista, cart = 6, 4, 5

local function texts(own: number, text: string): (api.Description, api.DescriptionResult, number) -> ()
    return function(e: api.Description, r: api.DescriptionResult, _: number)
        if e.kind == "artifact" and e.id == own then r.text = text
        elseif e.kind == "artifact" and e.id == cart then r.text = say("wog.201.ammo_description")
        elseif e.kind == "artifactName" and e.id == cart then r.text = say("wog.201.ammo_name") end
    end
end

return table.freeze({tent=texts(tent, say(148000)), ballista=texts(ballista, say("wog.201.ballista_description"))})
