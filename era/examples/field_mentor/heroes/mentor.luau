--!strict
local E = require("../api/events")
local M = require("../api/commander")
local State = require("../api/state")
local words = require("../api/text").field_mentor

local skill, talent = M.skill, M.talent
local promotions = 10
local training = State.record()
local previous = training.counter()
local balanced = training.flag()

local function rules(e: E.CommanderRules, r: E.CommanderRulesResult)
    r.enabled = true
    r.starts = true
    r.maxLevel = promotions
    r.maxRank = 4
    r.limit = 3
end

-- The first promotion costs 500 XP, the second another 1,000, and so on.
local function nextLevel(level: number): number
    if level >= promotions then return 0 end
    return 250 * (level + 1) * (level + 2)
end

local function lesson(e: E.CommanderProgress): number | {number}
    local c = e.npc
    if c.level == 0 then return skill.health end
    if c.level == 4 then return { M.unlock(talent.twice), M.unlock(talent.freeAttack) } end
    -- The computer prefers the weaker stat. Full skills drop out of the menu.
    if c.skills[skill.attack] > c.skills[skill.defense] then return { skill.defense, skill.attack } end
    return { skill.attack, skill.defense }
end

local function progress(e: E.CommanderProgress, r: E.CommanderProgressResult)
    M.train(e, r, nextLevel, lesson)
    if r.action ~= "promote" or (r.learn ~= skill.attack and r.learn ~= skill.defense) then return end
    -- Only a confirmed drill changes the streak. A talent leaves it intact.
    local last = previous.get(e.memory)
    local drill = r.learn + 1
    balanced.set(r.memory, last > 0 and last ~= drill)
    previous.set(r.memory, drill)
end

local function stats(e: E.CommanderStats, r: E.CommanderStatsResult)
    local c = e.npc
    r.sheet = "custom"
    r.title = words.title()
    r.classText = words.summary()
    r.description = words.training()
    r.next = nextLevel(c.level)
    r.attack = 6 + 3 * c.skills[skill.attack]
    r.defense = 6 + 3 * c.skills[skill.defense]
    r.hp = 40 + 12 * c.level + 30 * c.skills[skill.health]
    r.low = 6 + c.level
    r.high = 10 + c.level
    r.speed = if balanced.get(e.memory) then 7 else 6
    r.twice = M.has(c.abilities, talent.twice)
    r.freeAttack = M.has(c.abilities, talent.freeAttack)
    r.worth = M.worth(e, r)
end

local function button(e: E.ScreenControls, r: E.ScreenControlsResult)
    M.button(e, r, words.hint())
end

-- The paper estimate of the game knows no Commander.
local function engage(e: E.Engaging, r: E.EngagingResult)
    if e.people == 0 and not r.decided and (e.attacker or e.defender) then r.play = true end
end

local function settle(e: E.BattleResult, r: E.BattleResultResult)
    if e.stage == "settle" then
        r.commander = if e.survived then "survive" else "protect"
    end
end

return table.freeze({
    rules = rules, progress = progress, stats = stats, button = button, open = M.open,
    engage = engage, deploy = M.deploy, settle = settle,
})
