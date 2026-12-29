--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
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

type Offer = {read piece: W.Piece, read use: E.ItemUse, read label: string}

local function offer(hero: W.Hero, piece: W.Piece): Offer?
    local id, place, packed = piece.artifact, piece.place, not piece.worn
    local artifact = W.game:artifact(id)
    -- War machines and the spell book stay.
    if not artifact or (not packed and place >= 14 and place <= 18) then return nil end
    local scroll = piece.spell
    if id == item.spellScroll and (scroll < 0 or scroll > spell.summonAir) then return nil end
    local use: E.ItemUse = {gain = "none", slot = 0, packed = false, amount = 0, days = 0}
    local room = if id == item.spellScroll then 32767 - hero.mana else hero.experienceRoom
    local level = if scroll >= 0 then assert(W.game:spell(scroll)).level else 0
    if not exchange(use, id, 2 ^ artifact.quality, level, hero:skill(C.skill.learning), place - 1, packed, 100, room) then
        return nil
    end
    local text = T.sacrifice
    local name = if scroll >= 0 then G.name("spell", scroll) else G.name("artifact", id)
    local gift = if use.gain == "mana" then text.mana({artifact = name, mana = use.amount})
        elseif use.gain == "experience" then text.experience({artifact = name, experience = use.amount})
        else text.movement({artifact = name, movement = use.amount, days = use.days})
    local label = if packed then text.packed({place = place, gift = gift}) else text.worn({place = place, gift = gift})
    return {piece = piece, use = use, label = label}
end

-- Every copy the hero can spare.
local function offers(hero: W.Hero): {Offer}
    local found: {Offer} = {}
    for _, items in ipairs({hero.worn, hero.pack}) do
        for _, piece in ipairs(items) do
            local gift = offer(hero, piece)
            if gift then table.insert(found, gift) end
        end
    end
    return found
end

local function announce(e: E.HeroServices, r: E.HeroServicesResult)
    if #offers(assert(e.hero)) > 0 then r.title = T.sacrifice.title() end
end

local function sacrifice(e: E.ServiceChosen, _: E.ServiceChosenResult)
    local hero = assert(e.hero)
    local found, rows = offers(hero), {}
    for i, gift in ipairs(found) do rows[i] = gift.label end
    if #rows == 0 then return end
    local row = W.ui:pick("{" .. T.sacrifice.title() .. "}", rows)
    if not row then return end
    local gift = found[row]
    local use = gift.use
    if not W.ui:ask(T.sacrifice.confirm({gift = gift.label})) then return end
    -- A full table of effects must not cost a banner.
    if use.gain == "movement" and not hero:hasten(use.amount, use.days) then return end
    if not gift.piece:remove() then return end
    if use.gain == "mana" then
        hero.mana += use.amount
    elseif use.gain == "experience" then
        hero:addExperience(use.amount)
    end
end

-- Spend the smallest scroll that meets the need, or the largest left.
type Slots = {read [number]: number}
local function scrollSlot(levels: Slots, rate: number, need: number, pack: Slots): number
    local best, value = -1, 0
    for slot = 0, #levels - 1 do
        if levels[slot] <= 0 or pack[slot] ~= item.spellScroll then continue end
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

-- A computer hero who is about to fight a person burns up to three scrolls to
-- fill the mana to 40, 60 and 80 percent. A hero far above the enemy saves them.
local function supplies(e: E.HeroFights, _: E.HeroFightsResult)
    local hero, foe = e.hero, e.opponent
    local owner, enemy = hero.owner, if foe then foe.owner else nil
    if not foe or not owner or owner.human or not enemy or not enemy.human then return end
    local rate = rates[W.game.difficulty + 1]
    for step = 0, 2 do
        if hero.level - foe.level > 10 - step * 5 or hero.mana >= 32767 then return end
        local need = math.modf(hero.maxMana * (40 + 20 * step) / 100) - hero.mana
        if need <= 0 then continue end
        local best: W.Piece? = nil
        local value = 0
        for _, piece in ipairs(hero.pack) do
            local scroll = if piece.artifact == item.spellScroll then W.game:spell(piece.spell) else nil
            if not scroll or scroll.level <= 0 then continue end
            local gift = scrollMana(scroll.level, rate)
            if (value < need and gift > value) or (gift >= need and gift < value) then
                best, value = piece, gift
            end
        end
        if not best then return end
        best:remove()
        hero.mana += math.min(32767 - hero.mana, value)
    end
end

return table.freeze({announce = announce, sacrifice = sacrifice, provisions = provisions, supplies = supplies})
