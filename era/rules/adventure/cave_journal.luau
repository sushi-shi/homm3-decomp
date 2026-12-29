--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")

local site = State.slots()
local rooms = site.counter()
local passages = site.counters(4)
local entered = site.flag()
local healed = site.counter()
local variants = site.counter()

-- The contract journal exposes these first four fields as hero lessons.
local hero = State.slots()
local studied = hero.counters(4)
local lastLesson = hero.counter()
local lastHire = hero.counter()
local treasure = hero.counter()

-- The current encounter can resume after a prompt or battle.
local meeting = State.memo()
local passage = meeting.counter()
local gift = meeting.counter()
local artifact = meeting.counter()
local prior = meeting.counter()
local record = table.freeze({
    count = rooms, passage = passages, entered = entered, healed = healed, variants = variants,
    studied = studied, lastLesson = lastLesson, lastHire = lastHire, treasure = treasure,
    selected = passage, gift = gift, artifact = artifact, prior = prior,
    -- The hideout and the hermit are mutually exclusive passages.
    guards = gift,
})

local words = T.adventure_cave
local gold = C.resource.gold
local cargo = table.freeze({
    "rare books", "mandrake roots", "tulip bulbs", "toys", "wine", "dog armor", "three-handed swords", "spent wands",
})
local lessons = table.freeze({"Wealth", "Combat", "Magic", "Voodoo"})
local mastery = table.freeze({
    "Double gold from treasure chests.", "Your troops can retaliate repeatedly.",
    "Cast twice in the first round.", "Melee attacks strip flight and shooting.",
})
local spells = table.freeze({41, 53, 27, 43})
local step = table.freeze({
    door = 0, challenge = 1, entered = 2, explore = 3, passage = 4, battle = 5, won = 6, bargain = 7,
    rogueVictory = 8, search = 9, survivor = 10, fate = 11, study = 12, worship = 13,
})

-- The cargo index is the hero's journal slot. Each buyer takes all lots
-- at once. The tavern only buys toys when it also serves as a market.
local buyers: {[number]: {item: number, price: number}} = {
    [88] = {item = 0, price = 1000}, [89] = {item = 0, price = 2000},
    [90] = {item = 0, price = 3000}, [112] = {item = 2, price = 2000},
    [113] = {item = 1, price = 5000}, [98] = {item = 3, price = 1000},
    [95] = {item = 4, price = 2000}, [23] = {item = 5, price = 2000},
    [51] = {item = 6, price = 2000}, [47] = {item = 7, price = 4000},
}

local function enter(e: E.AdventureEnter, r: E.AdventureEnterResult)
    local visit = e.visit
    if visit.object == 57 then
        if visit.human then r.task = "trail" end
        return
    end
    local buyer = buyers[visit.object]
    if not buyer or (visit.object == 98 and not e.market) then return end
    local count = e.cargo[buyer.item]
    local room = 2147483647 - math.max(0, visit.wallet.resources[gold])
    if count < 1 or count > room // buyer.price then return end
    r.item = buyer.item
    r.cargo = count
    r.payment.change[gold] = count * buyer.price
    if visit.human then
        r.ask = true
        r.text = words.sellCargo({gold = r.payment.change[gold], goods = cargo[buyer.item + 1]})
        r.found = words.payment()
        r.declined = words.keptGoods()
    end
end

local function notes(e: E.HeroNotes, r: E.HeroNotesResult)
    for i, subject in ipairs(lessons) do
        local progress = e.lessons[i - 1]
        if progress ~= 0 then
            r.lines[i - 1] = words.lessonProgress({benefit = mastery[i], progress = progress, subject = subject})
        end
    end
    for i, goods in ipairs(cargo) do
        local count = e.cargo[i - 1]
        if count ~= 0 then r.lines[4 + i - 1] = words.cargo({count = count, goods = goods}) end
    end
end

local function quote(e: E.AdventureQuote, r: E.AdventureQuoteResult)
    if e.lessons[0] >= 3 and e.goods.kind == "chest" then
        r.increase = math.max(0, math.min(e.goods.quantity, e.goods.limit - e.goods.quantity))
    end
end

return table.freeze({
    record = record, enter = enter, notes = notes, quote = quote, step = step,
    cargo = cargo, lessons = lessons, mastery = mastery, spells = spells,
})
