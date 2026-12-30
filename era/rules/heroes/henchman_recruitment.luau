--!strict
-- How a creature becomes the Henchman of a hero. The player clicks the crest
-- on the hero screen or answers the question before a battle, the computer
-- takes its best shooter into the first battle.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Training = require("../battle/troop_training")
local Roster = require("./companion_roster")
local Growth = require("./henchman_growth")
local Henchmen = require("./henchmen")
local Settings = require("./henchman_settings")
local game, ui = W.game, W.ui

type Henchman = Henchmen.Henchman
local banner = C.item.warlordsBanner
-- A row that the list lacks, and less than any creature shoots or is worth.
local noRow, worthless = -1, -1

-- The troops that can serve, none if the hero has to keep the last creature.
-- An enhanced Henchman who still stands comes back in exchange.
local function eligible(hero: W.Hero, h: Henchman): {W.Troop}
    local total: C.Amount, list = 0, {} :: {W.Troop}
    for _, troop in ipairs(hero.army.troops) do
        total += troop.count
        if Roster.eligible(troop.creature) then table.insert(list, troop) end
    end
    local returning = Henchmen.enhanced() and h.status == "active"
    return if total < 2 and game.rules.leastStacks > 0 and not returning then {} else list
end

-- The old Henchman joins the troops and shares what it has learned with
-- them. With a full army the player has to make room.
local function comeBack(hero: W.Hero, unit: C.Creature, points: number)
    local counts, sums = table.create(7, 0), table.create(7, 0)
    for _, troop in ipairs(hero.army.troops) do
        if troop.creature ~= unit then continue end
        counts[troop.slot], sums[troop.slot] = troop.count, Training.experience:get(troop) * troop.count
    end
    if not hero.army:add(unit, 1) then hero:offerTroops(unit, 1) end
    if not Henchmen.rates().ranks then return end
    for _, troop in ipairs(hero.army.troops) do
        if troop.creature == unit and troop.count == counts[troop.slot] + 1 then
            Training.experience:set(troop, (sums[troop.slot] + points) // troop.count)
            return
        end
    end
end

local function choose(hero: W.Hero, h: Henchman, troop: W.Troop): boolean
    local enhanced = Henchmen.enhanced()
    local old = {unit = if enhanced and h.status == "active" then h.unit else C.creature.none, points = h.training}
    -- The last of a stack leaves its banners with the hero.
    if troop.count == 1 and Training.banners:get(troop) > hero.packRoom then return false end
    h.unit, h.status = troop.creature, "active"
    if not enhanced then h.experience = 0 end
    h.training = if Henchmen.rates().ranks then Training.experience:get(troop) else 0
    troop.count -= 1
    if old.unit >= C.creature.first then comeBack(hero, old.unit, old.points) end
    Henchmen.save(hero, h)
    return true
end

-- The hero has no Henchman and the game does not ask again. A banner comes
-- back, and without room for it the Henchman stays.
local function refuse(hero: W.Hero, h: Henchman)
    if h.unit >= C.creature.first and h.order > Training.order.none and not hero:stow(banner) then return end
    -- Whoever refuses at once keeps the banner that comes for free.
    if h.status ~= "new" then h.order = Training.order.none end
    h.status, h.unit, h.experience, h.training = "declined", C.creature.none, 0, 0
    Henchmen.save(hero, h)
end

-- True if another creature serves now.
local function enlist(hero: W.Hero, h: Henchman): boolean
    local text, troops = T.henchmen, eligible(hero, h)
    if #troops == 0 then return false end
    local rows: {string} = {}
    for _, troop in ipairs(troops) do table.insert(rows, assert(game:creature(troop.creature)).name) end
    local dismiss = if h.unit >= C.creature.first then #rows + 1 else noRow
    if dismiss > 0 then table.insert(rows, text.dismiss()) end
    table.insert(rows, T.henchman_settings.cancel())
    local row = ui:radio(text.choose(), rows, #rows)
    if row and row == dismiss then refuse(hero, h) end
    return row ~= nil and row <= #troops and choose(hero, h, troops[row])
end

-- Before the first battle of a hero without one.
local function offer(e: E.HeroFights, _: E.HeroFightsResult)
    local hero = e.hero
    local h, owner = Henchmen.of(hero), hero.owner
    if not h or h.status ~= "new" or not owner or not owner.human or #eligible(hero, h) == 0 then return end
    if not ui:ask(T.henchmen.offerRecruit(), {C.picture.color, owner.color}) then
        refuse(hero, h)
    elseif enlist(hero, h) then
        ui:refresh()
    end
end

-- The best shooter, or the strongest without one. The creature stays in the
-- army as well. A Henchman of the computer never changes: a fallen one waits
-- for the next visit to a town.
local function appoint(battle: W.Battle, side: C.Side, hero: W.Hero, h: Henchman)
    local best, shots, fight = C.creature.none, worthless, worthless
    local function consider(unit: C.Creature)
        local kind = if Roster.eligible(unit) then game:creature(unit) else nil
        if kind and (kind.shots > shots or (kind.shots == shots and kind.fightValue > fight)) then
            best, shots, fight = unit, kind.shots, kind.fightValue
        end
    end
    if h.status == "new" then
        for _, troop in ipairs(hero.army.troops) do consider(troop.creature) end
        for _, stack in ipairs(if best < C.creature.first then battle:stacks(side) else {}) do
            if stack.alive then consider(stack.creature) end
        end
        if best < C.creature.first then return end
        h.unit, h.status = best, "active"
    end
    if h.status ~= "active" then return end
    if Henchmen.rates().ranks and h.order == Training.order.none then
        for _, piece in ipairs(hero.pack) do
            if piece.artifact ~= banner then continue end
            h.order = Training.order.health + G.roll(0, 8)
            piece:remove()
            break
        end
    end
    Henchmen.save(hero, h)
end

-- A town of the player brings a fallen Henchman back for gold.
local function revive(hero: W.Hero, h: Henchman, asking: boolean)
    local owner, numbers, text = hero.owner, Growth.measure(hero, h, 0), T.henchmen
    if h.status ~= "dead" or not owner or not numbers then return end
    local gold = Growth.price(hero, h, numbers.level)
    if asking and not ui:ask(text.revive({level = numbers.level, gold = gold}), {C.picture.monster, h.unit}) then return end
    if owner:resource(C.resource.gold) < gold or (gold > 0 and not owner:take(C.resource.gold, gold)) then
        if asking then ui:message(text.needRevivalGold()) end
        return
    end
    h.status = "active"
    Henchmen.save(hero, h)
end

local function arrive(e: E.Visiting, _: E.VisitingResult)
    local hero, object = assert(e.hero), assert(e.object)
    local town, h = object.town, Henchmen.of(hero)
    if town and h and hero.owner and town.owner == hero.owner then revive(hero, h, e.human) end
end

-- ------------------------------------------------------ the banner

-- The list for a banner: the nine orders, back to the hero, and Cancel.
export type BannerRow = number
local bannerRow = table.freeze({
    health = 1, attack = 2, defense = 3, damage = 4, speed = 5, learning = 6, piercing = 7, guard = 8,
    response = 9, returned = 10, cancel = 11,
})
local function command(hero: W.Hero, h: Henchman)
    local text = T.enhanced_henchmen
    local row: BannerRow? = ui:radio(text.bannerTitle(), {
        text.health(), text.attack(), text.defense(), text.damage(), text.speed(), text.experience(),
        text.piercing(), text.blocking(), text.retaliation(), text.returnBanner(), T.henchman_settings.cancel(),
    }, h.order)
    if not row or row > bannerRow.returned or (row == bannerRow.returned and not hero:stow(banner)) then return end
    h.order = if row == bannerRow.returned then Training.order.none else row
    Henchmen.save(hero, h)
end

local function carried(hero: W.Hero): W.Piece?
    for _, piece in ipairs(hero.pack) do
        if piece.artifact == banner then return piece end
    end
    return nil
end

-- A fallen Henchman takes a banner unless it can be revived here.
local function equip(hero: W.Hero, h: Henchman)
    if h.unit < C.creature.first or h.order > Training.order.none
        or (h.status ~= "active" and Henchmen.rates().anywhere) then return end
    local text, piece = T.enhanced_henchmen, carried(hero)
    if not piece then
        ui:message(text.noBanner(), {C.picture.artifact, banner})
    elseif ui:ask(text.giveBanner(), {C.picture.artifact, banner}) and piece:remove() then
        h.order = Training.order.health
        Henchmen.save(hero, h)
    end
end

-- ------------------------------------------------- the crest of the hero

local function help(): string
    local rates, settings = Henchmen.rates(), T.henchman_settings
    local text = T.henchmen.help({health = G.measure("health", 0, {of = "wog_henchmen", high = 1000000})})
    if rates.anywhere then text ..= " " .. settings.reviveHint() end
    if rates.ranks then text ..= " " .. T.enhanced_henchmen.bannerHint() end
    if G.enabled("henchman_settings") then text ..= " " .. settings.growthHint() end
    return text
end

-- A right click does all that applies, one after another.
local function manage(hero: W.Hero, h: Henchman)
    local rates = Henchmen.rates()
    if h.unit < C.creature.first and enlist(hero, h) and (rates.ranks or not rates.anywhere) then ui:refresh() end
    if rates.anywhere then revive(hero, h, true) end
    if rates.ranks then
        equip(hero, h)
        if h.order > Training.order.none and h.unit >= C.creature.first then command(hero, h) end
    elseif not rates.anywhere then
        ui:message(help())
    end
end

local function crest(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    local h = Henchmen.of(hero)
    -- Ctrl with the left button belongs to the banners of the troops.
    if not hero or not h or (e.ctrl and not e.right) then return end
    r.handled = true
    local owner = hero.owner
    local own = owner ~= nil and owner == e.player and owner.present
    if e.right then
        if own and e.ctrl and G.enabled("henchman_settings") and not game.network then
            Settings.edit()
        elseif own and not e.ctrl and Henchmen.enhanced() then
            manage(hero, h)
        else
            ui:message(help())
        end
    elseif own and ui.held == banner and h.unit >= C.creature.first and h.order == Training.order.none
        and Henchmen.rates().ranks then
        -- The banner on the mouse pointer goes over to the Henchman.
        if ui:release() then
            h.order = Training.order.health
            Henchmen.save(hero, h)
            command(hero, h)
        end
    elseif h.unit >= C.creature.first then
        local offers = own and #eligible(hero, h) > 0
        local words, picture = Growth.sheet(hero, h, offers), {C.picture.monster, h.unit}
        if not offers then
            ui:message(words, picture)
        elseif ui:ask(words, picture) then
            enlist(hero, h)
        end
    elseif not own or #eligible(hero, h) == 0 then
        ui:message(T.henchmen.cannotRecruit())
    else
        enlist(hero, h)
    end
    ui:refresh()
end

return table.freeze({offer = offer, appoint = appoint, arrive = arrive, crest = crest})
