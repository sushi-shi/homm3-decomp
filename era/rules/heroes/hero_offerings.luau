--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local spell = require("./hero_spells").id
local item = C.item

-- Artifact classes are flags. Only treasure through relic have an
-- experience value, even if a special item can occupy the same slot.
local rarity: {[number]: number} = table.freeze({[2] = 1, [4] = 2, [8] = 3, [16] = 4})
local rates = table.freeze({80, 100, 130, 160, 200})

local function scrollMana(level: number, rate: number): number
    local points = G.measure("power", 0, {level = level, high = 1000000})
    return points * rate // 100
end

-- The quote covers one copy. The game rechecks the item and available
-- room before consuming it and settling the reward.
local function exchange(use: E.ItemUse, id: number, quality: number, level: number, learning: number,
    slot: number, packed: boolean, rate: number, room: number): boolean
    local amount = 0
    local days = 0
    if id == item.spellScroll and level > 0 then
        amount = math.min(room, scrollMana(level, rate))
        use.gain = "mana"
    elseif id == item.warlordsBanner then
        amount = 500 * rate // 100
        days = G.measure("duration", 0, {low = 1, high = 50})
        use.gain = "movement"
    elseif id > item.firstAidTent and id ~= item.artifactLock and id ~= item.highlightedSlot then
        local rank = rarity[quality]
        if rank then
            local xp = G.measure("reward", 0, {rank = learning, level = rank, high = 1000000})
            amount = math.min(room, 1000000, xp * rate // 100)
            use.gain = "experience"
        end
    end
    if amount <= 0 then
        use.gain = "none"
        use.amount = 0
        use.days = 0
        use.slot = 0
        use.packed = false
        return false
    end
    use.amount = amount
    use.days = days
    use.slot = slot
    use.packed = packed
    return true
end

local function sacrifice(e: E.HeroCommand, r: E.HeroCommandResult)
    if e.control ~= "artifact" or not e.interactive or e.down or e.view ~= "hero"
        or e.owner < 0 or e.owner ~= e.viewer or e.held >= 0 then return end
    local artifact = e.artifact
    local id = artifact.item
    if id == item.spellScroll and (artifact.spell < 0 or artifact.spell > spell.air) then return end
    local use = r.use
    if not exchange(use, id, artifact.quality, artifact.level, artifact.learning, e.slot, artifact.packed, 100, e.room) then
        return
    end
    local name = if id == item.spellScroll then artifact.name else G.name("artifact", id)
    local text = T.sacrifice
    if use.gain == "mana" then
        r.prompt = text.mana({artifact = name, mana = use.amount})
    elseif use.gain == "experience" then
        r.prompt = text.experience({artifact = name, experience = use.amount})
    else
        r.prompt = text.movement({artifact = name, movement = use.amount, days = use.days})
    end
    r.action = "confirm"
end

-- Spend the smallest scroll that meets the need, or the largest left.
-- The pre-battle list already excludes every other kind of artifact.
local function scrollSlot(levels: {number}, rate: number, need: number, pack: {number}?): number
    local best, value = -1, 0
    for slot = 0, #levels - 1 do
        if levels[slot] <= 0 or (pack and pack[slot] ~= item.spellScroll) then continue end
        local gift = scrollMana(levels[slot], rate)
        if (value < need and gift > value) or (gift >= need and gift < value) then
            best, value = slot, gift
        end
    end
    return best
end

local function provisions(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "ready" or e.player < 0 or e.player >= #e.players
        or e.players[e.player].human or e.day <= 1 then return end
    if e.subject == "summary" then
        r.walk = "inventories"
        return
    end
    local hero = e.hero
    if e.subject ~= "hero" or not hero.inspected then return end
    local rate = rates[e.difficulty + 1]
    local pack = hero.inventory.pack
    if e.step == 0 and hero.mana * 5 < hero.maxMana then
        local levels = hero.details.level
        local slot = scrollSlot(levels, rate, hero.maxMana - hero.mana, pack)
        if slot >= 0 and exchange(r.use, item.spellScroll, 0, levels[slot], 0, slot, true, rate, 32767 - hero.mana) then
            r.step = 1
            return
        end
    end
    if e.step <= 1 and hero.haste < 500 then
        for slot = 0, #pack - 1 do
            if pack[slot] == item.warlordsBanner then
                exchange(r.use, item.warlordsBanner, 0, 0, 0, slot, true, rate, 0)
                r.step = 2
                return
            end
        end
    end

    -- Young heroes can trade spare low-rarity items. Keep equipped items
    -- and components, including the parts of a future combination.
    if hero.level >= 15 then return end
    local room = 2147483647 - math.max(0, hero.experience)
    for slot = 0, #pack - 1 do
        local id, quality = pack[slot], hero.details.quality[slot]
        if id <= item.firstAidTent or quality > 4 or hero.details.component[slot] then continue end
        if id >= item.axeOfSmashing and (id < item.crimsonShieldOfRetribution or id > item.gateKey) then continue end
        if exchange(r.use, id, quality, 0, hero.skills[C.skill.learning], slot, true, rate, room) then return end
    end
end

local function supplies(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage ~= "supplies" or e.human or e.rival < 0 or not e.enemyHuman
        or e.level - e.opponentLevel > 10 - e.step * 5 or e.mana >= 32767 then return end
    local rate = rates[e.difficulty + 1]
    r.more = e.step < 2
    local need = math.modf(e.capacity * (40 + 20 * e.step) / 100) - e.mana
    if need <= 0 then return end
    local slot = scrollSlot(e.scrolls, rate, need, nil)
    if slot < 0 then
        r.more = false
        return
    end
    local gain = math.min(32767 - e.mana, scrollMana(e.scrolls[slot], rate))
    if gain <= 0 then return end
    r.consume = true
    r.slot = slot
    r.mana = gain
end

return table.freeze({sacrifice = sacrifice, provisions = provisions, supplies = supplies})
