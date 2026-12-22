--!strict
-- ERA Scripts 786. Each worn diplomatic artifact counts as one rank.
local api = require("./api")
local function bargain(e: api.Bargain, r: api.BargainResult)
    r.discount = 10 * (e.mastery + e.artifacts)
    r.hostile = true
end
local ids = require("./ids")
local text = require("./english").es786
local format = require("./messages").format
local ranks = {"Basic", "Advanced", "Expert"}

local function describe(e: api.Description, r: api.DescriptionResult)
    local n = 1
    local name = string.match(r.text, "^%b{}") or ""
    if e.kind == "skill" and e.id == ids.skill.diplomacy and e.rank > 0 then
        name = "{" .. ranks[e.rank] .. " Diplomacy}"
        n = e.rank
    elseif e.kind ~= "artifact" or e.id < ids.artifact.statesmansMedal
        or e.id > ids.artifact.ambassadorsSash then return end
    r.text = name .. format(text.descA, {percent1=n*10}) .. "\n" ..
        format(text.descB, {percent2=if e.kind == "skill" then n*20 else 10})
    if e.kind == "skill" and e.scholars then
        r.text ..= "\n" .. format(text.scholar, {percent=n * 10})
    end
end
return { onBargain = bargain, onDescription = describe }
