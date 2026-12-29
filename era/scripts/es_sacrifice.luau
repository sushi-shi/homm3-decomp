--!strict
--@option 796
-- ERA Scripts 796. Ctrl-click a worn item or one of the displayed backpack items.
local api = require("./api")
local ids = require("./ids")
local a = ids.artifact
local inventory = require("./inventory")
local say = require("./text_es796").say
local scale = {80, 100, 130, 160, 200}
local value = {[2]=500, [4]=750, [8]=1500, [16]=3000}

local function scrollMana(level: number, rate: number): number
    return 15 * level * rate // 100
end

local function experience(base: number, learning: number, rate: number): number
    return (base * (20 + learning) // 20) * rate // 100
end

local function click(e: api.HeroCommand, r: api.HeroCommandResult)
    local item = inventory.selected(e)
    local view = e.artifact
    if item < 0 or not e.ctrl or e.phase == "input"
        or (not view.packed and e.slot >= 13 and e.slot <= 17) then return end
    local use = r.use
    if item == a.spellScroll then
        if view.spell < 0 or view.level <= 0 then return end
        use.gain, use.amount = "mana", scrollMana(view.level, 100)
        if e.phase == "start" then r.prompt = say("es.796.scroll", {spell=view.name, sp=use.amount}) end
    elseif item == a.warlordsBanner then
        use.gain, use.amount, use.days = "movement", 500, 3
        if e.phase == "start" then r.prompt = say("es.796.banner") end
    else
        local base = value[view.quality]
        if not base then return end
        use.gain, use.amount = "experience", experience(base, view.learning, 100)
        if e.phase == "start" then r.prompt = say("es.796.art", {exp=use.amount}) end
    end
    use.packed, use.slot = view.packed, e.slot
    r.action = if e.phase == "start" then "confirm" else "consumeItem"
end

-- Each actual exchange resumes on a fresh hero. Passes with no
-- eligible item fall through without consuming a step.
local function morning(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "ready" or e.player < 0 or e.players[e.player].human or e.day <= 1 then return end
    if e.subject == "summary" then
        r.walk = "inventories"
        return
    end
    if e.subject ~= "hero" or not e.hero.inspected then return end
    local h, use = e.hero, r.use
    local rate = scale[e.difficulty+1]
    if e.step == 0 and h.mana * 5 < h.maxMana then
        for slot=0,63 do
            local level = h.details.level[slot]
            if h.inventory.pack[slot] == a.spellScroll and level > 0 then
                use.packed, use.slot, use.gain = true, slot, "mana"
                use.amount = scrollMana(level, rate)
                r.step = 1
                return
            end
        end
    end
    if e.step <= 1 and h.haste < 500 then
        for slot=0,63 do
            if h.inventory.pack[slot] == a.warlordsBanner then
                use.packed, use.slot, use.gain = true, slot, "movement"
                use.amount, use.days = 500 * rate // 100, 3 * rate // 100
                r.step = 2
                return
            end
        end
    end
    if h.level >= 15 then return end
    for slot=0,63 do
        local item, quality = h.inventory.pack[slot], h.details.quality[slot]
        local base = value[quality]
        if item >= 0 and item ~= a.spellScroll and (item < 146 or (157 <= item and item <= 160))
            and base and quality <= 4 and not h.details.component[slot] then
            use.packed, use.slot, use.gain = true, slot, "experience"
            use.amount = experience(base, h.skills[ids.skill.learning], rate)
            return
        end
    end
end

-- Three passes, each with a fresh view of the remaining backpack. An
-- empty pass can still be followed by one with a higher mana threshold.
local function supplies(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage ~= "supplies" or e.human or e.rival < 0 or not e.enemyHuman then return end
    if e.level - e.opponentLevel > 10 - e.step * 5 then return end
    r.more = e.step < 2
    if e.mana >= e.capacity * (40 + 20 * e.step) // 100 then return end
    for i = 0, 63 do
        if e.scrolls[i] > 0 then
            local gift = scrollMana(e.scrolls[i], scale[e.difficulty + 1])
            r.consume, r.slot, r.mana = true, i, math.min(32767 - e.mana, gift)
            return
        end
    end
end

return { onHeroCommand = api.at(470, click), onTurn = api.at(2000, morning),
    onBattlePrepare = api.at(480, supplies) }
