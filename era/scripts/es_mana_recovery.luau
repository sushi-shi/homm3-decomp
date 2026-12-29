--!strict
-- ERA Scripts 787
local api = require("./api")
local ids = require("./ids")
local text = require("./english").es787
local rank = { "Basic", "Advanced", "Expert" }

-- The original variables round after each single-precision operation.
local function single(value: number): number
    local result = string.unpack("f", string.pack("f", value))
    assert(type(result) == "number")
    return result
end

local function recover(e: api.ManaRecovery, r: api.ManaRecoveryResult)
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
    r.details = text.heroScr
    r.mapHint = text.advMap
end

local function item(e: api.Artifact, r: api.ArtifactResult)
    if e.id >= ids.artifact.charmOfMana and e.id <= ids.artifact.mysticOrbOfMana then
        r.cost = (e.id - ids.artifact.charmOfMana + 1) * 1000
        if e.id == ids.artifact.mysticOrbOfMana then r.rarity = 2 end
    end
end

local function detail(n: number): string
    local s = string.gsub(text.desc, "@percent1@", tostring(n * 3))
    s = string.gsub(s, "@min1@", tostring(n))
    s = string.gsub(s, "@percent2@", tostring(n * 20))
    return (string.gsub(s, "@min2@", tostring(n * 20)))
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == ids.skill.mysticism and e.rank > 0 then
        r.text = "{" .. rank[e.rank] .. " Mysticism}" .. detail(e.rank)
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == ids.skill.mysticism then
        r.text = text.spec
    elseif e.kind == "artifact" and e.id >= ids.artifact.charmOfMana and e.id <= ids.artifact.mysticOrbOfMana then
        r.text = (string.match(r.text, "^%b{}") or "") .. detail(e.id - ids.artifact.charmOfMana + 1)
    end
end

return { onManaRecovery = recover, onDescription = describe, onArtifact = item }
