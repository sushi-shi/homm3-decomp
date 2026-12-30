--!strict
-- The computer dresses its heroes: for travel in the morning, for the night
-- when its turn ends, and for a battle that a person watches.
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Ranks = require("./rival_ranks")
local Artifacts = require("../heroes/artifact_kinds")
local Origins = require("../heroes/hero_origins")

local item, skill, spell, P = C.item, C.skill, C.spell, C.place
local game = W.game
local packRoom = 64
-- Head to feet, the places for other items, and the last one of those. The
-- war machines and the spell book between them stay with their hero.
local places: {C.Place} = {P.head, P.shoulders, P.neck, P.rightHand, P.leftHand, P.torso, P.rightRing, P.leftRing,
    P.feet, P.misc1, P.misc2, P.misc3, P.misc4, P.misc5}

-- How the day goes on: `rest` means that the night comes next, `refill` that
-- spell points come back by themselves.
type Purpose = {night: boolean, battle: boolean, refill: boolean}
-- What an artifact is worth to a hero. One worth swapping is kept although
-- it is worth nothing now.
type Worth = {points: number, swap: boolean}

local function wears(hero: W.Hero, id: C.Item): boolean
    return (hero:equipped(id) or 0) > 0
end

local function copies(hero: W.Hero, id: C.Item, scroll: C.Spell, wornOnly: boolean): C.Amount
    if id ~= item.spellScroll then
        return (hero:equipped(id) or 0) + (if wornOnly then 0 else hero:packed(id) or 0)
    end
    local count = 0
    for _, list in ipairs(if wornOnly then {hero.worn} else {hero.worn, hero.pack}) do
        for _, piece in ipairs(list) do
            if piece.artifact == id and piece.spell == scroll then count += 1 end
        end
    end
    return count
end

local function leadsDragons(hero: W.Hero): boolean
    local army = hero.army
    for _, troop in ipairs(if army then army.troops else {}) do
        local creature = game:creature(troop.creature)
        if creature and creature:is(C.trait.dragon) then return true end
    end
    return false
end

local helps = Artifacts.helps
local function appraise(hero: W.Hero, id: C.Item, scroll: C.Spell, way: Purpose): Worth
    local artifact = game:artifact(id)
    if not artifact then return {points = -1, swap = false} end
    local price = math.max(0, artifact.price)
    local rest = way.night and not way.battle
    local function worth(points: C.Amount): Worth return {points = points, swap = false} end
    local function swap(points: C.Amount): Worth return {points = points, swap = true} end
    local function has(id: C.Skill): boolean return (hero:skill(id) or 0) > 0 end

    if copies(hero, id, scroll, true) > 1 then return worth(0) end
    if artifact.set >= 0 or id == item.armageddonsBlade then return worth(price * 5) end

    if Artifacts.income(id) then
        return swap(if rest and not G.enabled("backpack") then price // 5 else 0)
    elseif table.find(helps.growth, id) then
        return swap(if rest and game.weekday == C.weekday.sunday then price // 15 else 0)
    elseif table.find(helps.mana, id) then
        return swap(if rest and not way.refill and hero.mana < hero.maxMana then price * 3 else 0)
    elseif table.find(helps.necromancy, id) then
        return worth(if has(skill.necromancy) then price else 0)
    elseif table.find(helps.resistance, id) then
        return worth(if has(skill.magicResistance) then price * 2 else price // 2)
    elseif table.find(helps.archery, id) then
        return worth(if has(skill.archery) then price * 2 else 0)
    elseif table.find(helps.eagleEye, id) then
        return worth(if has(skill.eagleEye) then price else 0)
    elseif table.find(helps.diplomacy, id) then
        return worth(if G.enabled("artifact_boost") or has(skill.diplomacy) then price else 0)
    end

    if id == item.spellScroll then
        if hero:knows(scroll) then return worth(0) end
        if scroll == spell.flight or scroll == spell.dimensionWalk or scroll == spell.portal then
            local tome = if scroll == spell.portal then item.tomeOfEarthMagic else item.tomeOfAirMagic
            if wears(hero, tome) then return worth(0) end
            return swap(if way.night or way.battle then 0 else 15000)
        end
    elseif id == item.tomeOfFireMagic or id == item.tomeOfWaterMagic then
        return worth(5000)
    elseif id == item.orbOfInhibition or id == item.recantersCloak then
        return worth(if wears(hero, item.armageddonsBlade) or has(skill.magicResistance) or has(skill.sorcery) then 0 else price)
    elseif id == item.orbOfVulnerability then
        return worth(if wears(hero, item.armorOfTheDamned) and wears(hero, item.orbOfInhibition) then price else 0)
    elseif id == item.orbOfDrivingRain then
        return worth(if hero.id == C.hero.galdwyn then price else 2000)
    elseif id == item.orbOfTempestuousFire then
        if hero:canCast(spell.firestorm) then return worth(price * 5) end
        return worth(if G.enabled("remagic") then price else 2000)
    elseif id == item.sphereOfPermanence then
        return worth(25000)
    elseif id == item.badgeOfCourage then
        return worth(if wears(hero, item.orbOfInhibition) then price else 26000)
    elseif id == item.vialOfDragonBlood then
        return swap(if leadsDragons(hero) then price else 0)
    elseif id == item.spiritOfOppression then
        return worth(if has(skill.leadership) then 0 else price)
    elseif id == item.pendantOfCourage then
        return worth(price // math.max(1, hero:skill(skill.leadership) or 0))
    elseif id == item.pendantOfDispassion then
        return worth(if wears(hero, item.orbOfInhibition) or wears(hero, item.badgeOfCourage) then price else 20000)
    elseif id == item.necklaceOfSwiftness then
        return worth(11000)
    elseif id == item.ringOfTheWayfarer then
        return worth(5500)
    elseif id == item.necklaceOfOceanGuidance or id == item.bootsOfLevitation or id == item.seaCaptainsHat then
        return swap(if has(skill.navigation) and not way.battle and not G.enabled("backpack") then price else 0)
    elseif id == item.equestriansGloves or id == item.bootsOfSpeed then
        return swap(if rest and not G.enabled("backpack") then 90000 else 0)
    elseif id == item.angelWings then
        return swap(if way.night or way.battle then 0 else price)
    elseif id == item.spellbindersHat or id == item.armorOfWonder or id == item.dragonScaleShield then
        return worth(6500)
    elseif id == item.titansCuirass then
        return worth(7000)
    elseif id == item.shacklesOfWar or id == item.diplomatsSuit then
        return worth(0)
    end
    return worth(price)
end

local function appraisePiece(hero: W.Hero, piece: W.Piece?, way: Purpose): number
    return if piece then appraise(hero, piece.artifact, piece.spell, way).points else -1
end

-- Two places take rings and five take other items. Every other kind of artifact
-- has only one.
local function onlyPlace(place: C.Place): boolean
    return place ~= P.rightRing and place ~= P.leftRing and place < P.misc1
end

-- The only place for an artifact, or among rings and other items the place
-- with the least useful one. An empty place is best.
local function placeFor(hero: W.Hero, id: C.Item, way: Purpose): C.Place?
    local best: C.Place?, lowest = nil, 0
    for _, place in ipairs(places) do
        if not hero:fits(id, place) then continue end
        if onlyPlace(place) then return place end
        local points = appraisePiece(hero, hero:holds(place), way)
        if best == nil or points < lowest then best, lowest = place, points end
    end
    return best
end

-- Would this artifact serve a hero better than the one in its place?
type Offer = {better: boolean, swap: boolean, place: C.Place?}
local function compare(hero: W.Hero, id: C.Item, scroll: C.Spell, way: Purpose): Offer
    local place = placeFor(hero, id, way)
    -- Some are kept in the pack only.
    if not place then return {better = false, swap = true, place = nil} end
    local own = appraise(hero, id, scroll, way)
    local better = own.points > 0 and copies(hero, id, scroll, true) == 0
        and own.points > appraisePiece(hero, hero:holds(place), way)
    return {better = better, swap = own.swap, place = place}
end

local function makeRoom(hero: W.Hero, place: C.Place?): boolean
    local worn = if place then hero:holds(place) else nil
    return not worn or worn:stow()
end

-- What the hero wears, by place, and then the contents of the backpack.
local function everything(hero: W.Hero): {W.Piece}
    local all: {W.Piece} = {}
    for _, list in ipairs({hero.worn, hero.pack}) do
        for _, piece in ipairs(list) do table.insert(all, piece) end
    end
    return all
end

-- Neither a spell book, the Grail nor a war machine.
local function common(id: C.Item): boolean
    return id == item.spellScroll or not Artifacts.special(id)
end

local function isPart(id: C.Item): boolean
    local artifact = game:artifact(id)
    return artifact ~= nil and artifact.part >= 0
end

-- How many copies of an artifact a hero keeps.
local function most(id: C.Item): C.Amount
    -- Original bug: a hero shall have a Warlord's Banner for each of its stacks,
    -- but the best one hands all but one of them to the second, and none is
    -- offered to a hero who has one.
    return if id == item.warlordsBanner and G.enabled("original_fixes") then 7 else 1
end

-- A hero offers spare gear and parts of sets to all the stronger ones.
local function share(heroes: {W.Hero}, donor: W.Hero, way: Purpose)
    for _, hero in ipairs(heroes) do
        if hero.id == donor.id then return end
        local room = packRoom - #hero.pack
        for _, piece in ipairs(everything(donor)) do
            if room <= 0 then break end
            local id, scroll, worn = piece.artifact, piece.spell, piece.worn
            if not common(id) then continue end
            local part = isPart(id)
            if worn and not part
                and appraise(donor, id, scroll, way).points > appraise(hero, id, scroll, way).points then continue end
            local offer = compare(hero, id, scroll, way)
            if offer.better then
                if not makeRoom(hero, offer.place) then continue end
            elseif copies(hero, id, scroll, false) >= most(id) or not part and not offer.swap then
                continue
            end
            if piece:pass(hero) then room = packRoom - #hero.pack end
        end
    end
end

-- Every set whose parts the hero carries is put together.
local function assemble(hero: W.Hero)
    local carried: {[C.Item]: boolean} = {}
    local begun: {[C.Item]: boolean} = {}
    local any = false
    for _, piece in ipairs(everything(hero)) do
        local artifact = game:artifact(piece.artifact)
        if artifact and artifact.part >= 0 then
            carried[artifact.id] = true
            begun[artifact.part] = true
            any = true
        end
    end
    if not any then return end
    local parts: {[C.Item]: {C.Item}} = {}
    for id = item.centaursAxe, item.last do
        local artifact = game:artifact(id)
        if not artifact or not begun[artifact.part] then continue end
        local list = parts[artifact.part] or {}
        table.insert(list, id)
        parts[artifact.part] = list
        if not carried[id] then begun[artifact.part] = false end
    end
    for id = item.centaursAxe, item.last do
        local artifact = game:artifact(id)
        if not artifact or artifact.set < 0 or not begun[artifact.set] then continue end
        for _, part in ipairs(parts[artifact.set] or {}) do
            local chosen: W.Piece? = nil
            for _, piece in ipairs(everything(hero)) do
                -- One in the pack is taken before one that is worn.
                if piece.artifact == part then chosen = piece end
            end
            if chosen then chosen:remove() end
        end
        hero:equip(id)
    end
end

-- Wear a set that lies in the pack. The first one may undress the hero, for
-- it can lock places all over the body.
local function wearSet(hero: W.Hero, id: C.Item, undress: boolean, way: Purpose): boolean
    if copies(hero, id, spell.none, false) == 0 then return false end
    if wears(hero, id) then return true end
    if undress then
        local worn: {W.Piece} = {}
        for _, place in ipairs(places) do
            local piece = hero:holds(place)
            if piece then table.insert(worn, piece) end
        end
        if packRoom - #hero.pack < #worn then return false end
        for _, piece in ipairs(worn) do
            if not piece:stow() then return false end
        end
    end
    local place = placeFor(hero, id, way)
    if not place or hero:holds(place) then return false end
    for _, piece in ipairs(hero.pack) do
        if piece.artifact == id then return piece:wear(place) == true end
    end
    return false
end

local function wearSets(hero: W.Hero, way: Purpose)
    local undress = true
    local function try(id: C.Item): boolean
        if not wearSet(hero, id, undress, way) then return false end
        undress = false
        return true
    end
    if way.night and game.weekday == C.weekday.sunday then try(item.statueOfLegion) end
    local elixir = try(item.elixirOfLife)
    local full = hero.maxMana
    if way.night and not way.refill and full > 0 and hero.mana * 100 < full * 85 then try(item.wizardsWell) end
    if Origins.home(hero) == C.faction.necropolis and not way.battle then try(item.cloakOfTheUndeadKing) end
    try(item.angelicAlliance)
    try(item.armageddonsBlade)
    -- The Dragon Father comes earlier only without the Elixir.
    if not elixir then try(item.powerOfTheDragonFather) end
    try(item.barbarianLordsAxeOfFerocity)
    try(item.armorOfTheDamned)
    try(item.bowOfTheSharpshooter)
    if elixir then try(item.powerOfTheDragonFather) end
end

-- What nobody needs goes from the strongest hero to the second one, or is
-- sold for two fifths of its price. As many of a useful one stay as a hero keeps.
local function spare(heroes: {W.Hero}, rank: C.Row, hero: W.Hero, piece: W.Piece, seen: C.Amount,
    useful: boolean, way: Purpose)
    local id, scroll = piece.artifact, piece.spell
    local artifact, owner = game:artifact(id), hero.owner
    if not artifact or not owner or useful and copies(hero, id, scroll, false) <= most(id) then return end
    if rank == 1 then
        local second = heroes[2]
        if not second then return end
        local offer = compare(second, id, scroll, way)
        if offer.better and not makeRoom(second, offer.place) then return end
        if offer.better or offer.swap then
            piece:pass(second)
            return
        end
    end
    if artifact.set >= 0 or id == item.armageddonsBlade or id == item.warlordsBanner and seen < 8 then return end
    local price = artifact.price * 2 // 5
    if price > 0 and owner:give(C.resource.gold, price) then piece:remove() end
end

local function dress(heroes: {W.Hero}, rank: C.Row, hero: W.Hero, way: Purpose)
    wearSets(hero, way)
    local current = game.current
    local owner = hero.owner
    local trades = current ~= nil and owner ~= nil and current.color == owner.color
    local seen: {[C.Item]: C.Amount} = {}
    for _, piece in ipairs(hero.pack) do
        local id, scroll = piece.artifact, piece.spell
        local artifact = game:artifact(id)
        if not artifact or not common(id) then continue end
        seen[id] = (seen[id] or 0) + 1
        if artifact.set >= 0 then continue end
        local offer = compare(hero, id, scroll, way)
        if offer.better and offer.place then
            piece:wear(offer.place)
        elseif trades then
            spare(heroes, rank, hero, piece, seen[id], artifact.part >= 0 or offer.swap, way)
        end
    end
end

local function purpose(night: boolean, battle: boolean): Purpose
    return {night = night, battle = battle, refill = G.enabled("evening_refill")}
end

-- The weakest hero gives first, so that things can move up all the way.
local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or player.human then return end
    local heroes, way = Ranks.list(player), purpose(false, false)
    for rank = #heroes, 1, -1 do
        local hero = heroes[rank]
        share(heroes, hero, way)
        assemble(hero)
        dress(heroes, rank, hero, way)
    end
end

local function evening(e: E.TurnEnded, _: E.TurnEndedResult)
    local player = e.player
    if not player or player.human then return end
    local heroes, way = Ranks.list(player), purpose(true, false)
    for rank, hero in ipairs(heroes) do
        assemble(hero)
        dress(heroes, rank, hero, way)
    end
end

-- A person fights a hero of the computer. After its own turn that hero is
-- dressed for the night.
local function battle(e: E.HeroFights, _: E.HeroFightsResult)
    local hero, enemy = e.hero, e.enemy
    local owner = hero.owner
    if not owner or owner.human or not enemy or not enemy.human then return end
    local current = game.current
    local way = purpose(not current or current.color ~= owner.color, true)
    dress(Ranks.list(owner), Ranks.position(hero), hero, way)
end

return table.freeze({morning = morning, evening = evening, battle = battle})
