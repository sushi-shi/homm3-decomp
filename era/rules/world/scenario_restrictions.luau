--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local I = C.item
local Draw = require("./world_draws")

local switches = {
    "divine_dwellings", "tower_training", "leave_troops", "leave_artifacts",
    "loyal_troops", "demolition", "accumulating_dwellings", "accumulating_guards",
    "sylvan_centaurs", "no_cheats",
}

local function settings(_e: E.EngineOptions, r: E.EngineOptionsResult)
    if not Draw.owns(switches) then return end
    r.normalDwellings = not G.enabled("divine_dwellings")
    r.towers = G.enabled("tower_training")
    r.rejoin = G.enabled("loyal_troops")
    r.leaveTroops = r.rejoin or G.enabled("leave_troops")
    r.leaveArtifacts = G.enabled("leave_artifacts")
    r.demolition = G.enabled("demolition")
    r.gatherCreatures = G.enabled("accumulating_dwellings")
    r.gatherGuards = G.enabled("accumulating_guards")
    r.centaurs = G.enabled("sylvan_centaurs")
    r.noCheats = G.enabled("no_cheats")
end

local artifactRules = {
    "grounded_relics", "sealed_tomes", "no_magic_suppression", "no_shackles", "no_campaign_relics",
    "no_rare_relics", "no_commander_relics", "no_banners", "no_ferocity", "no_assembly", "wild_relics",
}
local exclusions = {
    {key = "grounded_relics", items = {I.bootsOfLevitation, I.angelWings, I.seaCaptainsHat, I.necklaceOfOceanGuidance}},
    {key = "sealed_tomes", items = {I.tomeOfAirMagic, I.tomeOfEarthMagic, I.tomeOfFireMagic, I.tomeOfWaterMagic, I.spellbindersHat}},
    {key = "no_magic_suppression", items = {I.recantersCloak, I.orbOfInhibition, I.orbOfVulnerability}},
    {key = "no_shackles", items = {I.shacklesOfWar}},
    {key = "no_campaign_relics", items = {I.vialOfDragonBlood, I.armageddonsBlade}},
    {key = "no_rare_relics", items = {I.magicWand, I.goldTowerArrow, I.monstersPower, I.crimsonShieldOfRetribution, I.dragonheart, I.gateKey}},
}
local ferocityParts = {I.ogresClubOfHavoc, I.targOfTheRampagingOgre, I.tunicOfTheCyclopsKing, I.crownOfTheSupremeMagi}

-- Restrict new offers only. Quest objects and inventory items stay usable.
local function artifacts(e: E.MapOptions, r: E.MapOptionsResult)
    if not Draw.owns(artifactRules) then return end
    for _, rule in ipairs(exclusions) do
        if G.enabled(rule.key) then
            for _, id in ipairs(rule.items) do r.artifacts[id] = 1 end
        end
    end
    if G.enabled("wild_relics") then
        for id = I.magicWand, I.monstersPower do
            if r.artifacts[id] < 0 then r.artifacts[id] = 0 end
        end
    end
    if G.enabled("no_commander_relics") or not e.commanders then
        for id = I.axeOfSmashing, I.slavasRingOfPower do r.artifacts[id] = 1 end
    end
    if G.enabled("no_banners") or not e.trained then r.artifacts[I.warlordsBanner] = 1 end
    if G.enabled("no_ferocity") then
        r.artifacts[I.barbarianLordsAxeOfFerocity] = 1
        for _, part in ipairs(ferocityParts) do r.noAssembly[part] = true end
    end
    if G.enabled("no_assembly") then
        for id = I.centaurAxe, I.blankHorn do r.noAssembly[id] = true end
    end
    for id = I.blankHelmet, I.blankHorn do r.artifacts[id] = 1 end
end

local function extensions(_e: E.MapOptions, r: E.MapOptionsResult)
    r.extensions = true
end

local spellRules = {"ban_boats", "ban_flight", "ban_town_portal", "ban_scrying", "ban_armageddon"}
local spells: {[number]: {key: string, substitute: number}} = {
    [0] = {key = "ban_boats", substitute = 37}, [1] = {key = "ban_boats", substitute = 45},
    [7] = {key = "ban_boats", substitute = 68},
    [6] = {key = "ban_flight", substitute = 69}, [8] = {key = "ban_flight", substitute = 69},
    [9] = {key = "ban_town_portal", substitute = 38},
    [2] = {key = "ban_scrying", substitute = 62}, [3] = {key = "ban_scrying", substitute = 42},
    [4] = {key = "ban_scrying", substitute = 47}, [5] = {key = "ban_scrying", substitute = 53},
    [26] = {key = "ban_armageddon", substitute = 22},
}

local function everywhere(): boolean
    return not (G.enabled("filter_guilds") or G.enabled("filter_shrines") or G.enabled("filter_scholars")
        or G.enabled("filter_scrolls") or G.enabled("filter_heroes"))
end

local function magic(_e: E.MapOptions, r: E.MapOptionsResult)
    if not Draw.owns(spellRules) then return end
    for id = 0, #r.spells - 1 do
        local ban = spells[id]
        if ban and G.enabled(ban.key) then
            r.spells[id] = true
            r.substitute[id] = ban.substitute
        end
    end
    local all = everywhere()
    r.guild = all or G.enabled("filter_guilds")
    r.shrines = all or G.enabled("filter_shrines")
    r.scholars = all or G.enabled("filter_scholars")
    r.scrolls = all or G.enabled("filter_scrolls")
    r.starting = all or G.enabled("filter_heroes")
end

local function bannedScroll(id: number): boolean
    local ban = spells[id]
    return ban ~= nil and G.enabled(ban.key) and (G.enabled("filter_scrolls") or everywhere())
end

return table.freeze({
    settings = settings, artifacts = artifacts, extensions = extensions,
    magic = magic, bannedScroll = bannedScroll,
})
