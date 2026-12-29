--!strict
--@option 787
-- ERA Scripts 787
local api = require("./api")
local ids = require("./ids")
local say = require("./text_es787").say
local label = require("./text_wog_3").say
local rank = { "Basic", "Advanced", "Expert" }
-- era_progress.cpp inserts the hero and current spell points at display time.
local fields: {[string]: string | number} = {
    hero="@hero@", currSp="@currSp@", maxSp="@maxSp@", regenSp="@regenSp@",
}

-- The original variables round after each single-precision operation.
local function single(value: number): number
    local result = string.unpack("f", string.pack("f", value))
    assert(type(result) == "number")
    return result
end

local function recover(e: api.ManaRecovery, r: api.ManaRecoveryResult)
    if e.phase ~= "rate" and e.phase ~= "rules" then return end
    r.mode = "replace"
    if e.phase == "rules" then return end
    local coeff = 1 + e.mysticism + e.difficulty
    if e.specialist and e.mysticism > 0 then coeff += 1 end
    if e.charm then coeff += 1 end
    if e.talisman then coeff += 2 end
    if e.orb then coeff += 3 end
    local indoor = e.visit or e.guild > 0
    if not e.visit then coeff += math.max(e.guild - 1, 0) end
    local minimum = (if indoor then 20 else 1) * coeff
    local percent = (if indoor then 20 else 3) * coeff
    local restore = math.max(minimum, math.floor(single(single(e.maximum / 100) * percent)))
    r.rate = if e.well then e.maximum else math.min(restore, e.maximum)
    -- manaHint supplies the hero and the current and maximum spell points.
    r.details = say("es.787.heroScr", fields)
    r.mapHint = say("es.787.advMap", fields)
end

local function item(e: api.Artifact, r: api.ArtifactResult)
    if e.id >= ids.artifact.charmOfMana and e.id <= ids.artifact.mysticOrbOfMana then
        r.cost = (e.id - ids.artifact.charmOfMana + 1) * 1000
        if e.id == ids.artifact.mysticOrbOfMana then r.rarity = 2 end
    end
end

local function detail(n: number): string
    return say("es.787.desc", {percent1=n*3, min1=n, percent2=n*20, min2=n*20})
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == ids.skill.mysticism and e.rank > 0 then
        -- Lines 30-40 use the current skill name, including any braces WoG added to it.
        local title = if e.rankName ~= "" then e.rankName else rank[e.rank]
        r.text = "{" .. title .. " " .. api.name("skill", e.id) .. "}" .. detail(e.rank)
        if api.profile.wog_mysticism ~= nil then
            r.text ..= "\n"
            for level = 1, e.rank do r.text ..= say("wog.35.desc" .. level) end
        end
        if api.profile.wog_mysticism_ii ~= nil then
            r.text ..= "\n" .. label(tostring(175151 + e.rank))
        end
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == ids.skill.mysticism then
        r.text = say("es.787.spec")
    elseif e.kind == "artifact" and e.id >= ids.artifact.charmOfMana and e.id <= ids.artifact.mysticOrbOfMana then
        r.text = (string.match(r.text, "^%b{}") or "") .. detail(e.id - ids.artifact.charmOfMana + 1)
    end
end

return { onManaRecovery = recover, onDescription = describe, onArtifact = item }
