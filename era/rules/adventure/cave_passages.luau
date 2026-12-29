--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("../api/visit")
local journal = require("./cave_journal")
local rogues = require("./cave_rogues")

local saved = journal.record
local step = journal.step
local words = T.adventure_cave
local creature = C.creature
local gold = C.resource.gold
local cave = V.sites.cave
local empty, archers, den, graves, mirror = 0, 1, 2, 4, 8
local hideout, hermit, pool, orb, cache, altar = 9, 10, 11, 12, 13, 14
local rooms = {
    "Sharpshooter ambush", "Basilisk den", "Minotaur maze", "Haunted graves",
    "Golem vault", "Lich sanctuary", "Familiar hive", "Mirror chamber", "Rogue hideout",
    "Hermit", "Enchanted pool", "Crystal orb", "Hidden cache", "Ancient altar",
}
-- The first four chambers pay in resources. The rest give trade goods.
local monsters = {
    {unit = creature.sharpshooter, count = 70, gold = 5000, goods = C.resource.sulfur},
    {unit = creature.greaterBasilisk, count = 84, gold = 7000, goods = C.resource.mercury},
    {unit = creature.minotaurKing, count = 56, gold = 8000, goods = C.resource.gems},
    {unit = creature.ghost, count = 210, gold = 3000, goods = C.resource.crystal},
    {unit = creature.goldGolem, count = 70, gold = 9000, goods = 0},
    {unit = creature.powerLich, count = 77, gold = 5000, goods = 1},
    {unit = creature.familiar, count = 175, gold = 4000, goods = 3},
    {unit = creature.crusader, count = 7, gold = 5000, goods = 2},
}
local gifts = {C.item.firstAidTent, C.item.ringOfVitality, C.item.ringOfLife, C.item.vialOfLifeblood}
local favors = {"Poison attacks", "Forked Magic Arrow", "Double level-one troops' health",
    "Each round adds Attack, Defense and Speed"}
local mana = {15, 25, 10, 10}
local visions = {"Reveal enemy heroes", "Reveal enemy towns", "Hide your heroes", "Hide your towns"}
local cacheGold = {2000, 1500, 1000, 0}

local function generate(r: E.SiteStartResult | E.VisitResult)
    local count = G.roll(2, 4)
    saved.count.set(r.state, count)
    saved.variants.set(r.state, G.roll(1, 1000000))
    local first = G.roll(archers, mirror)
    saved.passage[0].set(r.state, first)
    local choices = {hideout, hermit, pool, orb, cache, altar}
    for room = archers, mirror do
        if room ~= first then table.insert(choices, room) end
    end
    for i = 1, count - 1 do
        local chosen = G.roll(1, #choices)
        saved.passage[i].set(r.state, choices[chosen])
        table.remove(choices, chosen)
    end
end

local function start(_: E.SiteStart, r: E.SiteStartResult)
    r.guard = "clear"
    generate(r)
end

local function describe(site: E.LandmarkView): string
    if not saved.entered.get(site.state) then return words.guarded() end
    local count = 0
    for i = 0, 3 do
        if saved.passage[i].get(site.state) > empty then count += 1 end
    end
    return if count > 0 then words.openPassages({count = count}) else words.cleared()
end

local function healingGift(e: E.Visit): number
    for _, item in ipairs(gifts) do
        for slot = 0, #e.worn - 1 do
            if e.worn[slot] == item then return slot end
        end
    end
    return -1
end

local function unburdened(e: E.Visit): boolean
    for _, slot in ipairs(V.wornSlots) do
        if e.worn[slot] >= 0 then return false end
    end
    for i = 0, #e.items - 1 do
        if e.items[i].id >= 0 then return false end
    end
    return true
end

local function lesson(e: E.Visit, r: E.VisitResult, at: number, subject: number, need: number)
    local known = saved.studied[subject].get(e.personal)
    if known >= 3 or saved.lastLesson.get(e.personal) == e.day then
        r.prompt = if known >= 3 then words.mastered() else words.studyTomorrow()
        return
    end
    local gift = -1
    local healed = bit32.lshift(1, at)
    if need == 1 and bit32.band(saved.healed.get(e.state), healed) == 0 and e.mastery[C.skill.firstAid] < 3 then
        gift = healingGift(e)
        if gift < 0 then
            r.prompt = words.healHermit()
            return
        end
    elseif need == 2 then
        for i = 1, math.min(4, saved.count.get(e.state)) do
            local room = saved.passage[i - 1].get(e.state)
            if room > empty and room <= hideout then
                r.prompt = words.clearCave()
                return
            end
        end
    elseif need == 3 and not unburdened(e) then
        r.prompt = words.leaveArtifacts()
        return
    end
    local benefit = journal.mastery[subject + 1]
    if e.phase == step.passage then
        saved.gift.set(r.memo, gift)
        saved.artifact.set(r.memo, if gift >= 0 then e.worn[gift] else -1)
        saved.prior.set(r.memo, known)
        local text = words.study({lesson = known + 1, subject = journal.lessons[subject + 1]})
        if gift >= 0 then text ..= "\n" .. words.offerGift({artifact = G.name("artifact", e.worn[gift])}) end
        V.ask(r, step.study, text .. "\n\n" .. words.atMastery({benefit = benefit}))
    elseif e.phase == step.study and known == saved.prior.get(e.memo) and gift == saved.gift.get(e.memo) and (gift < 0 or e.worn[gift] == saved.artifact.get(e.memo)) then
        if gift >= 0 then r.consume[gift] = true end
        if need == 1 then saved.healed.set(r.state, bit32.bor(saved.healed.get(e.state), healed)) end
        saved.studied[subject].set(r.personal, known + 1)
        saved.lastLesson.set(r.personal, e.day)
        if known == 2 then
            saved.passage[at].set(r.state, empty)
            r.prompt = benefit
        else
            r.prompt = words.lessonComplete()
        end
    end
end

local function takeCargo(r: E.VisitResult, item: number)
    r.journal.cargo[item] = math.min(2147483647, r.journal.cargo[item] + 1)
end

local function encounter(e: E.Visit, r: E.VisitResult, at: number, room: number, variant: number)
    local chamber = monsters[room]
    local unit = if room == graves and not e.expanded then creature.wraith else chamber.unit
    if e.phase == step.passage then
        V.ask(r, step.battle, words.challenge({count = chamber.count, room = rooms[room],
            troops = V.troopName(unit, chamber.count)}))
    elseif e.phase == step.battle then
        local layout = room + 2 + (if variant % 2 == 1 then 10 else 0)
        V.fight(r, step.won, unit, chamber.count, layout)
        r.settleChoice = "cancel"
        if room == den then r.command = "basilisks"
        elseif room == graves and e.expanded then r.command = "graves" end
    elseif e.phase == step.won and e.victory then
        saved.passage[at].set(r.state, empty)
        -- The den and the ghost crypt have their own encounter reward rules.
        if room == den or (room == graves and e.expanded) then return end
        r.payment.change[gold] = V.credit(e, gold, chamber.gold)
        V.picture(r.pictures[0], gold, r.payment.change[gold])
        local goods = chamber.goods
        if room <= graves then
            r.payment.change[goods] = V.credit(e, goods, 5)
            V.picture(r.pictures[1], goods, r.payment.change[goods])
            r.prompt = words.treasure()
        else
            takeCargo(r, goods)
            r.prompt = words.loot({goods = journal.cargo[goods + 1]})
        end
    end
end

local function wonder(e: E.Visit, r: E.VisitResult, at: number, room: number, variant: number)
    local flag = bit32.lshift(1, variant)
    local index = variant + 1
    if room == pool then
        local spell = journal.spells[index]
        if bit32.band(e.journal.pools, flag) ~= 0 then r.prompt = words.alreadyBlessed()
        elseif not e.allowed[spell] then r.prompt = words.dormant()
        else
            r.journal.pools = bit32.bor(r.journal.pools, flag)
            r.journal.since = e.day - (e.day - 1) % 7
            r.prompt = words.blessing({spell = G.name("spell", spell)})
        end
    elseif room == orb then
        if variant == 0 then
            r.job = "revealHeroes"
            r.radius = 3
        elseif variant == 1 then
            r.job = "revealTowns"
            r.radius = 4
        elseif variant == 2 then
            r.job = "hideHeroes"
            r.radius = 9
        else
            r.job = "hideTowns"
            r.radius = 16
        end
        r.prompt = visions[index]
    elseif room == cache then
        local amount = cacheGold[index]
        r.payment.change[gold] = V.credit(e, gold, amount)
        takeCargo(r, 4 + variant)
        saved.passage[at].set(r.state, empty)
        if amount > 0 then V.picture(r.pictures[0], gold, r.payment.change[gold]) end
        r.prompt = words.hiddenCache({goods = journal.cargo[4 + index]})
    elseif room == altar then
        local cost = mana[index]
        if bit32.band(e.journal.altars, flag) ~= 0 then r.prompt = words.alreadyActive()
        elseif e.mana < cost then r.prompt = words.needMana({mana = cost})
        elseif e.phase == step.passage then
            V.ask(r, step.worship, words.worship({mana = cost, power = favors[index]}))
        elseif e.phase == step.worship then
            r.mana = e.mana - cost
            r.journal.altars = bit32.bor(r.journal.altars, flag)
            r.journal.since = e.day - (e.day - 1) % 7
            r.prompt = words.offering()
        end
    end
end

local function door(e: E.Visit, r: E.VisitResult)
    local item = saved.treasure.get(e.personal)
    if item >= 7 then
        if not V.hasRoom(e) then
            r.prompt = words.fullBackpack()
            return
        end
        if V.canBuy(e, item) then
            r.artifact = item
            r.stow = true
            V.picture(r.pictures[0], V.icon.artifact, item)
        end
        saved.treasure.set(r.personal, 0)
        V.again(r, step.door, words.collectTreasure())
    elseif saved.count.get(e.state) == 0 then
        generate(r)
        V.again(r, step.door)
    elseif not saved.entered.get(e.state) then
        V.ask(r, step.challenge, words.enter())
    else
        V.again(r, step.explore)
    end
end

local function explore(e: E.Visit, r: E.VisitResult)
    local n = 0
    for i = 1, math.min(4, saved.count.get(e.state)) do
        local room = saved.passage[i - 1].get(e.state)
        if room > empty and room <= altar then
            V.row(r, n, words.passage({number = i, room = rooms[room]}), room, i - 1)
            n += 1
        end
    end
    if n > 0 then V.menu(r, step.passage, words.explore()) else r.prompt = words.deserted() end
end

local function visit(e: E.Visit, r: E.VisitResult)
    r.closed = true
    r.requireArmy = true
    if not e.human then return end
    if e.phase == step.door then
        door(e, r)
        return
    elseif e.phase == step.challenge then
        if e.choice == 1 then
            V.fight(r, step.entered, creature.infernalTroglodyte, 70, 1)
            r.command = "fork"
            r.settleChoice = "cancel"
        else
            r.reply = "cancel"
        end
        return
    elseif e.phase == step.entered and e.victory then
        saved.entered.set(r.state, true)
        V.again(r, step.explore)
        return
    end
    if not saved.entered.get(e.state) then return end
    if e.phase == step.explore then
        explore(e, r)
        return
    end
    local at = if e.phase == step.passage then e.selection.slot else saved.selected.get(e.memo)
    if at < 0 or at >= 4 or at >= saved.count.get(e.state) then return end
    if e.phase == step.search or e.phase == step.survivor or e.phase == step.fate then
        rogues.survivor(e, r, at)
        return
    end
    local room = saved.passage[at].get(e.state)
    -- The rogue menu replaces the passage key with its service key.
    local selected = if e.phase == step.bargain or e.phase == step.rogueVictory then hideout else e.selection.id - 1
    if room <= empty or room > altar or room ~= selected then
        r.reply = "refuse"
        return
    end
    if (e.phase == step.battle or e.phase == step.study or e.phase == step.worship) and e.choice ~= 1 then
        r.reply = "cancel"
        return
    end
    saved.selected.set(r.memo, at)
    local variant = bit32.extract(saved.variants.get(e.state), at * 4, 2)
    if room <= mirror then encounter(e, r, at, room, variant)
    elseif room == hideout then rogues.hideout(e, r, at, variant)
    elseif room == hermit then lesson(e, r, at, variant, bit32.extract(saved.variants.get(e.state), at * 4 + 2, 2))
    else wonder(e, r, at, room, variant) end
end

return V.site({
    id = cave,
    name = words.name,
    perEntrance = saved.lastHire,
    start = start,
    describe = describe,
    value = function(_: E.LandmarkView, _visitor: E.Adventure): number return 0 end,
    visit = visit,
})
