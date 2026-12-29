--!strict
--@option 760
-- ERA Scripts 760
local api = require("./api")
local merits = require("./merits")
local object = require("./ids").object
local say = require("./text_es760").say
local button = require("./text_buttons").say

-- What the battle log or a message says when an achievement acts.
local notes: {[string]: string} = {
    dragonbane="opt760.b2", punisher="opt760.b6", inquisitor="opt760.b7", ruffian="opt760.b8",
    witcher="opt760.b10", defender="opt760.b11", slayer="opt760.b13",
    scholar="opt760.m14", inspector="opt760.m5",
}

local function rank(progress: number, interval: number): number
    if interval < 20000 then return math.min(9, progress // interval) end
    local level = 0
    while progress >= interval and level < 9 do
        level += 1
        interval *= 2
    end
    return level
end

local function effectiveRank(earned: number, computer: boolean, difficulty: number, inspector: boolean): number
    if earned == 0 or not computer then return earned end
    -- Inspector alone can exceed rank nine on higher computer difficulties.
    return if inspector then earned + difficulty else math.min(9, earned + difficulty)
end

-- Some shipped translations close the colored name twice. Remove
-- only a surplus final brace, before inserting the player's own text.
local function awardTitle(hero: string): string
    local text = say("opt760.Header2", {HeroName="@HeroName@"})
    if string.sub(text, -1) == "}" then
        local _, opened = string.gsub(text, "{", "")
        local _, closed = string.gsub(text, "}", "")
        if closed == opened + 1 then text = string.sub(text, 1, -2) end
    end
    return (string.gsub(text, "@HeroName@", function() return hero end))
end

local function achievement(e: api.Achievement, r: api.AchievementResult)
    local rule = merits[e.kind]
    local interval = rule.interval
    local before = rank(e.progress, interval)
    local cap = if interval == 20000 then interval * 256 else interval * 9
    local gain = e.gain
    local active = effectiveRank(before, not e.human, e.difficulty, e.kind == "inspector")
    -- Difficulty changes the effect of an earned rank, never the number
    -- of visits required for the next one.
    r.progress = math.clamp(e.progress + gain, 0, cap)
    r.rank = rank(r.progress, interval)
    r.increase = r.rank > before
    -- Lines 668-689 keep the neutral achievement active for the opening
    -- cue. Only the stack changes in drawMerits require a human attacker.
    r.effect = active * rule.effect
    -- Line 721: a blessing of 200 more points of movement a day for each new rank.
    if e.kind == "courier" then r.effect = rule.effect end
    if notes[e.kind] then r.note = say(notes[e.kind], {HeroName=e.hero}) end
    if e.kind == "witcher" or e.kind == "invader" or e.kind == "defender"
        or e.kind == "slayer" then
        r.trigger = e.roll < r.effect
    elseif e.kind == "scholar" then
        r.trigger = e.roll < active
    end
    local number, worth = tostring(rule.number), r.rank * rule.effect
    if e.detail then
        r.close = say("opt760.HintOk")
        r.title, r.hint = say("opt760.Header1", {HeroName=e.hero}), say("opt760.Hint1")
        if r.rank > 0 then
            r.message, r.goal = say("opt760.d" .. number, {Effect=worth}), say("opt760.c" .. number)
        else
            r.message = say("opt760.NoDescr")
            r.goal = r.message
        end
    elseif r.increase then
        r.close = say("opt760.HintOk")
        r.panel = e.kind == "treasure" or e.kind == "collector"
        r.title = awardTitle(e.hero)
        r.message = say(if e.kind == "collector" then "opt760.d1q" else "opt760.d" .. number, {Effect=worth})
        if e.kind == "treasure" then
            r.captions[0], r.captions[1] = e.hero, api.picture("opt760ra.def", 0, r.rank)
        elseif e.kind == "collector" then
            r.captions[0], r.captions[1] = "+25%", tostring(e.amount)
        end
    elseif gain < 0 and before > 0 then
        r.message = say("opt760.m10", {HeroName=e.hero, Rang=r.rank})
    end
end

-- Lines 31 to 48 without the HD mod: the button stands 15 pixels further right
-- and the words of the quest log beside it are gone.
local function buttons(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "hero" then return end
    local one = r.items[r.count]
    one.name, one.sprite = "Stars", "stars.def"
    one.hint, one.help = button("opt760.button"), button("opt760.button")
    one.x, one.y, one.width, one.height = 385, 430, 52, 36
    one.replaces = "questLabel"
    r.count += 1
end

local function press(e: api.ScreenCommand, r: api.ScreenCommandResult)
    -- Lines 55-58 require CM:F = 0 on release.
    if e.button == "Stars" and e.device == "left" and not e.down
        and not (e.shift or e.ctrl or e.alt) then r.action, r.panel = "panel", "achievements" end
end

-- A conquered town counts even without walls. The defending hero must
-- have held a fortification. The loser may have joined the winner by now.
local function victory(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage ~= "final" then return end
    if not e.finishHeroes or e.winner < 0 then return end
    if e.town and e.side == 0 then
        r.merits[0].kind, r.merits[0].gain = "invader", 1
    elseif e.fortified and e.side == 1 then
        r.merits[0].kind, r.merits[0].gain = "defender", 1
    end
    if e.loser >= 0 and e.defeated and not e.retreated and not e.surrendered then
        r.merits[1].kind, r.merits[1].gain = "slayer", 1
    end
end

local function quote(e: api.AdventureQuote, r: api.AdventureQuoteResult)
    local kind = e.goods.kind
    if kind ~= "chest" and kind ~= "pile" then return end
    local rule = if kind == "chest" then merits.treasure else merits.collector
    local active = effectiveRank(rank(e.progress, rule.interval), e.computer, e.difficulty, false)
    if kind == "chest" then
        r.increase = active * rule.effect // e.goods.unit
    else
        -- Collector adds to the award after the other rules have priced the pile.
        -- FU 760 draws even for a hero who has yet to earn a rank.
        r.atPickup = active // 4 + (if api.draw(0,3) < active % 4 then 1 else 0)
    end
end

local function finish(e: api.AdventureEnd, r: api.AdventureEndResult)
    if not e.arrived then return end
    local site, p = e.visit, e.progress
    local kind = site.object
    if kind == object.treasureChest then
        if site.subtype == 0 and e.collected then r.merit, r.gain = "treasure", 1 end
    elseif kind == object.resource then
        if e.collected then r.merit, r.gain = "collector", 1 end
    elseif kind == object.dragonUtopia then
        if p.stocked and (e.remaining ~= kind or p.empty) then r.merit, r.gain = "dragonbane", 1 end
    elseif kind == object.creatureBank then
        local ordinary = site.subtype < 13 or site.subtype > 16
        if ordinary and p.stocked and p.empty then r.merit, r.gain = "raider", 1 end
    elseif kind >= 88 and kind <= 90 then
        if p.book and not p.known and p.learned then r.merit, r.gain = "wisdom", 1 end
    elseif kind == object.mine then
        if p.previousOwner >= 0 or p.owner ~= site.wallet.player then return end
        r.merit, r.gain = "inspector", 1
        local active = effectiveRank(rank(p.inspector, merits.inspector.interval), p.computer, p.difficulty, true)
        local resource = p.resource
        if active > 0 and resource >= 0 and resource < 7 then
            local units = if resource == 0 or resource == 2 then 2 elseif resource == 6 then 1000 else 1
            r.change.payment.change[resource] = units * active
            if not p.computer then
                r.picture.kind, r.picture.id = resource, units * active
                r.text = say(notes.inspector, {HeroName=e.name})
            end
        end
    elseif kind == object.witchHut then
        if p.skill < 0 then return end
        r.merit = "witcher"
        r.gain = (if p.mastery > 0 then 1 else 0) - (if p.previousSkill > 0 then 1 else 0)
    elseif p.previousFlags ~= p.flags then
        r.merit, r.gain = "scholar", 1
        local active = effectiveRank(rank(p.scholar, merits.scholar.interval), p.computer, p.difficulty, false)
        -- Every new visit spends one roll, including the first at rank zero.
        if api.draw(0,9) < active then
            local stat = api.draw(0,3)
            if e.room[stat] < 1 then return end
            r.change.primary[stat] = 1
            r.picture.kind, r.picture.id = 31 + stat, 1
            if not p.computer then r.text = say(notes.scholar, {HeroName=e.name}) end
        end
    end
end

return {
    onAdventureEnd = api.at(-760, finish), onAdventureQuote = api.at(760, quote),
    onBattleReward = api.at(370, victory), onAchievement = achievement,
    onScreenControls = buttons, onScreenCommand = press,
}
