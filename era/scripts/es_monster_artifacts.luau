--!strict
-- ERA Scripts 769
local api = require("./api")
local a = require("./ids").artifact
local text = require("./english").es769
local format = require("./messages").format

local function seed(e: api.MonsterSeed, r: api.MonsterSeedResult)
    if e.loot >= 25 or e.disposition == 0 or e.artifact then return end
    local price = e.gold * e.count
    if price >= 40000 then r.quality = "relic"
    elseif price >= 12000 then r.quality = "major"
    elseif price >= 3000 then r.quality = "minor"
    elseif price >= 1000 then r.quality = "treasure" end
end

local function allowed(e: api.DropCandidate, r: api.DropCandidateResult)
    local id = e.artifact
    if id < a.centaurAxe or id == a.bootsOfSpeed or id == a.equestriansGloves
        or id == a.bootsOfLevitation or id == a.angelWings or
        (e.land and (id == a.necklaceOfOceanGuidance or id == a.seaCaptainsHat
            or id == a.admiralsHat)) then r.accept = false end
end

local function notice(e: api.MonsterNotice, r: api.MonsterNoticeResult)
    local template = if e.count == 1 then text.singEncounter else text.plurEncounter
    r.text = format(template, {mon=e.monster, art=e.artifact})
end

local function grant(e: api.Encounter, r: api.EncounterResult)
    if e.artifact < a.centaurAxe then return end
    r.award = true
    r.leave = format(text.leave, {hero=e.hero})
end

return { onMonsterSeed = seed, onDropCandidate = allowed, onMonsterNotice = notice, onEncounter = grant }
