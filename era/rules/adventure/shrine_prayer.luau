--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("./quest_visit")

local shrine = V.sites.shrine
local words = T.forgotten_shrine
local blessings = {27, 28, 29, 30, 31, 32, 33, 34, 36, 41, 43, 44, 46, 48, 49, 51, 53, 55, 56, 58}

local function name(e: E.Landmark, r: E.LandmarkResult)
    if e.id ~= shrine then return end
    r.name = words.name()
    r.prayer = true
end

local function query(e: E.AdventureQuery, r: E.AdventureQueryResult)
    if e.landmark.site ~= shrine then return end
    local spell = e.landmark.personal[0]
    if spell ~= 0 then
        V.hint(e, r, words.awaiting({spell = G.name("spell", spell)}))
    else
        V.hint(e, r, words.hint(), 600)
    end
end

local function pray(e: E.Visit, r: E.VisitResult)
    if not V.claim(e, r, shrine) then return end
    if e.personal[0] ~= 0 then
        r.prompt = words.alreadyBlessed({spell = G.name("spell", e.personal[0])})
        return
    end
    local minimum = G.measure("cost", 0, {low = 1})
    if e.movement < minimum then
        r.prompt = words.needMovement({movement = minimum})
        return
    end
    local available: {number} = {}
    for _, spell in ipairs(blessings) do
        if e.allowed[spell] then table.insert(available, spell) end
    end
    if #available == 0 then
        r.prompt = words.silent()
        return
    end
    if e.human then
        if e.phase == 0 then
            r.memo[0] = e.movement
            V.ask(r, 1, words.confirm({movement = e.movement}))
            return
        elseif e.choice ~= 1 then
            r.reply = "cancel"
            return
        elseif e.memo[0] ~= e.movement then
            r.reply = "refuse"
            return
        end
    end
    local spell = available[1 + G.roll(0, #available - 1)]
    r.personal[0] = spell
    r.movement = 0
    V.picture(r.pictures[0], V.icon.spell, spell)
    r.prompt = words.blessed({spell = G.name("spell", spell)})
end

local function recall(e: E.PrayerRecall, r: E.PrayerRecallResult)
    if e.spell ~= 0 then r.message = words.recall({spell = G.name("spell", e.spell)}) end
end

local function announce(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage ~= "blessings" or not (e.leftHuman or e.rightHuman) then return end
    local notices: {string} = {}
    for side = 0, #e.leaders - 1 do
        local leader = e.leaders[side]
        if leader.id >= 0 and leader.prayer ~= 0 then
            table.insert(notices, words.invoke({hero = leader.hero, spell = leader.spellName}))
        end
    end
    r.notice = table.concat(notices, "\n")
end

-- Terrain and stack immunities are applied on the field.
local function bless(e: E.Prayer, r: E.PrayerResult)
    if e.spell == 0 or e.unit < 0 or e.inhibition then return end
    if e.unit >= C.creature.catapult and e.unit <= C.creature.arrowTowers then return end
    r.duration = G.measure("duration", 0, {low = 1, high = 100})
    r.mastery = 3
end

return table.freeze({name = name, query = query, pray = pray, recall = recall, announce = announce, bless = bless})
