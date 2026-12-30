--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local spell = require("./hero_spells").id
local item = C.item

local rates = table.freeze({80, 100, 130, 160, 200})

local function scrollMana(level: number, rate: number): number
    local points = G.measure("power", 0, {level = level, high = 1000000})
    return points * rate // 100
end

-- What one copy gives.
type Use = {read gain: "mana" | "experience" | "movement", read amount: number, read days: number}
local function exchange(id: C.Item, quality: C.Quality, level: number, learning: C.Mastery, rate: number,
    room: number): Use?
    if id == item.spellScroll then
        local mana = if level > 0 then math.min(room, scrollMana(level, rate)) else 0
        return if mana > 0 then {gain = "mana", amount = mana, days = 0} else nil
    elseif id == item.warlordsBanner then
        return {
            gain = "movement", amount = 500 * rate // 100, days = G.measure("duration", 0, {low = 1, high = 50}),
        }
    end
    -- Only treasures, minor and major artifacts and relics have a value.
    if id <= item.firstAidTent or id == item.artifactLock or id == item.highlightedSlot
        or quality < C.quality.treasure or quality > C.quality.relic then return nil end
    local worth = G.measure("reward", 0, {rank = learning, level = quality, high = 1000000})
    local amount = math.min(room, 1000000, worth * rate // 100)
    return if amount > 0 then {gain = "experience", amount = amount, days = 0} else nil
end

type Offer = {read piece: W.Piece, read use: Use, read label: string}

local function offer(hero: W.Hero, piece: W.Piece): Offer?
    local id, place, packed = piece.artifact, piece.place, not piece.worn
    local artifact = W.game:artifact(id)
    -- War machines and the spell book stay.
    if not artifact or (not packed and place >= C.place.warMachine1 and place <= C.place.spellbook) then return nil end
    local scroll = piece.spell
    if id == item.spellScroll and (scroll < spell.first or scroll > spell.summonAirElemental) then return nil end
    local room = if id == item.spellScroll then 32767 - hero.mana else hero.experienceRoom
    local level = if scroll >= spell.first then assert(W.game:spell(scroll)).level else 0
    local use = exchange(id, artifact.quality, level, hero:skill(C.skill.learning), 100, room)
    if not use then return nil end
    local text = T.sacrifice
    local name = if scroll >= spell.first then G.name("spell", scroll) else G.name("artifact", id)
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

-- The smallest scroll that meets the need, or the largest left, and the mana
-- in it.
local function bestScroll(hero: W.Hero, rate: number, need: number): (W.Piece?, number)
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
    return best, value
end

local function burnScroll(hero: W.Hero, rate: number, need: number): boolean
    local scroll, mana = bestScroll(hero, rate, need)
    if not scroll or not scroll:remove() then return false end
    hero.mana += math.min(32767 - hero.mana, mana)
    return true
end

local function raiseBanner(hero: W.Hero, rate: number)
    for _, piece in ipairs(hero.pack) do
        if piece.artifact ~= item.warlordsBanner then continue end
        local use = exchange(piece.artifact, C.quality.special, 0, C.mastery.none, rate, 0)
        if use and hero:hasten(use.amount, use.days) then piece:remove() end
        return
    end
end

-- Young heroes give up spare artifacts of low rarity. They keep what they wear
-- and the parts of sets.
local function giveUp(hero: W.Hero, rate: number)
    if hero.level >= 15 then return end
    for _, piece in ipairs(hero.pack) do
        local id = piece.artifact
        local artifact = W.game:artifact(id)
        if not artifact or id <= item.firstAidTent or artifact.quality > C.quality.minor
            or artifact.set >= 0 or artifact.part >= 0
            or (id >= item.axeOfSmashing and id < item.crimsonShieldOfRetribution) or id > item.gateKey then
            continue
        end
        local use = exchange(id, artifact.quality, 0, hero:skill(C.skill.learning), rate, 2147483647 - hero.experience)
        if use then
            if piece:remove() then hero:addExperience(use.amount) end
            return
        end
    end
end

local function provisions(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or player.human or W.game.day == 1 then return end
    local rate = rates[W.game.difficulty + 1]
    for _, hero in ipairs(player.allHeroes) do
        if hero.mana * 5 < hero.maxMana then burnScroll(hero, rate, hero.maxMana - hero.mana) end
        if hero.haste < 500 then raiseBanner(hero, rate) end
        giveUp(hero, rate)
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
        if not burnScroll(hero, rate, need) then return end
    end
end

return table.freeze({announce = announce, sacrifice = sacrifice, provisions = provisions, supplies = supplies})
