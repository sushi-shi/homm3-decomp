--!strict
--@option 786
-- ERA Scripts 786. Each worn diplomatic artifact counts as one rank.
local api = require("./api")
local ids = require("./ids")

local function bargain(e: api.AdventureQuery, r: api.AdventureQueryResult)
    if e.purpose ~= "terms" then return end
    r.handled = true
    r.value = 10 * (e.mastery + e.artifacts)
    if e.offer.visit.object == ids.object.monster and e.disposition > 0 then r.mood = 10 end
end

local say = require("./text_es786").say
local added = require("./wog_text").added
local ranks = {"es.basic", "es.advanced", "es.expert"}

local function describe(e: api.Description, r: api.DescriptionResult)
    local n = 1
    local name = string.match(r.text, "^%b{}") or ""
    if e.kind == "skill" and e.id == ids.skill.diplomacy and e.rank > 0 then
        name = "{" .. say(ranks[e.rank]) .. api.name("skill", e.id) .. "}"
        n = e.rank
    elseif e.kind ~= "artifact" or e.id < ids.artifact.statesmansMedal
        or e.id > ids.artifact.ambassadorsSash then return end
    local stop, scholar = say("es.period"), say("es.786.scholar", {percent=n * 10})
    r.text = name .. say("es.786.descA", {percent1=n * 10})
    if e.kind == "skill" then
        r.text ..= say("es.endl") .. say("es.786.descB", {percent2=n * 20})
        if e.scholars then r.text ..= stop .. scholar end
    else
        r.text ..= stop .. say("es.786.descB", {percent2=10}) .. stop
        if e.scholars then r.text ..= scholar .. stop end
        r.text = string.sub(r.text, 1, -2) .. added(e.id, e.difficulty)
    end
end
return { onAdventureQuery = bargain, onDescription = describe }
