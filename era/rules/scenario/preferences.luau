--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local N = require("../api/numbers")
local State = require("../api/state")

-- What a player set under Game enhancements in the System Options. The
-- choices belong to the profile. Until one is made the launcher's number
-- counts, one bit per choice, and without that menu the usual choice.
export type Name = "upgrades" | "research" | "confirmOrders" | "skipSiege" | "ally" | "enemy"
    | "artifactSkills" | "artifactParts" | "mapLabels"
type Choice = {file: string, bit: number, usual: boolean}

local choices: {[Name]: Choice} = {
    upgrades = {file = "TownTraining", bit = 0, usual = true},
    research = {file = "SpellResearch", bit = 1, usual = true},
    confirmOrders = {file = "ConfirmOrders", bit = 2, usual = false},
    skipSiege = {file = "SkipSiege", bit = 3, usual = true},
    ally = {file = "AllyHero", bit = 4, usual = true},
    enemy = {file = "EnemyHero", bit = 5, usual = true},
    artifactSkills = {file = "ArtifactSkills", bit = 6, usual = true},
    artifactParts = {file = "ArtifactParts", bit = 7, usual = true},
    mapLabels = {file = "MapLabels", bit = 8, usual = true},
}
-- Research was settled when the guilds of this map were filled.
export type Research = number
local research = table.freeze({none = 0, off = 1, on = 2})
local settled = State.game("gem_settings.research") :: State.Global<Research>

local function chosen(name: Name): boolean
    local choice = choices[name]
    local menu = G.setting("gem_settings")
    if menu < 0 then return choice.usual end
    local launcher: C.Flag = if N.has(menu, choice.bit) then 1 else 0
    return State.profile(choice.file, launcher):get() ~= 0
end

local function on(name: Name): boolean
    if name == "research" and settled:get() ~= research.none then return settled:get() == research.on end
    return chosen(name)
end

local function choose(name: Name, value: boolean)
    State.profile(choices[name].file, 0):set(if value then 1 else 0)
end

local function settle()
    settled:set(if chosen("research") then research.on else research.off)
end

return table.freeze({research = research, on = on, chosen = chosen, choose = choose, settle = settle})
