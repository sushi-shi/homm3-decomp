--!strict
-- An Arch Mage and a Warden choose the spell that they cast. A click on a
-- picture buys the spell, one on its box chooses it as well.
--
--   +-----------------------------+
--   |            title            |
--   |  [1]   [2]   [3]  [4]  [5]  |
--   |   o     o     o    o    o   |
--   |  [6]   [7]   [8]  [9]  [10] |
--   |     [11]  [12]  [13]  [14]  |
--   |            [OK]             |
--   +-----------------------------+
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./career_basics")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Layout = require("./career_layouts")
local Officers = require("./career_officers")
local Roles = require("./career_officer_roles")
local Records = require("./class_records")
local game, ui = W.game, W.ui
local words = T.advanced_classes.officers
local spell = C.spell

local credits = {5, 10, 20, 30, 50}
local function pick(hero: W.Hero, c: Commanders.Commander, id: C.Spell, choose: boolean)
    local o, owner = Officers.profile(hero, c), hero.owner
    local initial, bought = Roles.factionSpell[c.faction], Careers.officerBook[id]
    local study = game:spell(id)
    if not owner or not study then return end
    if id ~= initial and not bought:on(hero) then
        local level = math.clamp(study.level, 1, 5)
        local price = G.measure("cost", 5000, {level = level, low = 1})
        if owner:resource(C.resource.gold) < price or o.kills < credits[level] then
            ui:message(words.spellRequires({credits = credits[level], gold = price}))
            return
        end
        if not ui:ask(words.learnSpell({spell = study.name, gold = price, credits = credits[level]}))
            or not owner:take(C.resource.gold, price) then return end
        -- A choice from an older save does not come back with the purchase.
        if Careers.officerSpell:get(hero) == id + 1 then Careers.officerSpell:set(hero, C.saved.none) end
        bought:mark(hero, true)
        ui:sound("Gold01.wav")
    end
    if choose then
        Careers.officerSpell:set(hero, if o.spell == id or id == initial then C.saved.none else id + 1)
        ui:sound("Button.wav")
    end
end

-- The items of the window: the pictures of the spells, their boxes and the title.
export type Control = number
local control = table.freeze({picture = 1, box = 40, title = 60})
local okay, box = Layout.button.okay, Layout.box
local function illustrated(hero: W.Hero, c: Commanders.Commander, school: {C.Spell}, window: W.Window)
    local numbers = {okay}
    for i, id in ipairs(school) do
        local study = game:spell(id)
        Layout.frame(window, i, id)
        if study then Layout.hint(window, i, study.name) end
        table.insert(numbers, i)
        table.insert(numbers, control.box + i - 1)
    end
    Layout.text(window, control.title, words.chooseSpell())
    Layout.hint(window, okay, words.confirmSpell())
    Layout.open(window, numbers)
    while true do
        local current = Officers.profile(hero, c).spell
        for i, id in ipairs(school) do
            Layout.frame(window, control.box + i - 1, if id == current then box.marked else box.empty)
        end
        local number, right = Layout.click(window, numbers)
        if not number or number == okay then return end
        local id = school[number] or school[number - control.box + 1]
        local study = if id then game:spell(id) else nil
        if right and study then
            ui:popup(study.text)
        elseif id then
            pick(hero, c, id, number >= control.box)
        end
    end
end

-- Without the pictures of the mod a list serves.
local function listed(hero: W.Hero, c: Commanders.Commander, school: {C.Spell})
    while true do
        local current, rows = Officers.profile(hero, c).spell, {} :: {string}
        for _, id in ipairs(school) do
            local study = game:spell(id)
            local line = if study then study.name else ""
            if id == current then
                line ..= " " .. words.selectedSpell()
            elseif id == Roles.factionSpell[c.faction] or Careers.officerBook[id]:on(hero) then
                line ..= " " .. words.knownSpell()
            end
            table.insert(rows, line)
        end
        table.insert(rows, words.done())
        local row = ui:pick(words.chooseSpell(), rows)
        if not row or row > #school then return end
        pick(hero, c, school[row], true)
    end
end

-- False if this officer cannot choose.
local function study(hero: W.Hero): boolean
    local c = Commanders.of(hero)
    local school = if c then Roles.schools[Careers.officer:get(hero)] else nil
    if not c or not school then return false end
    local window = ui:layout("com_spell.txt", Layout.dialog.officerSpells, false)
    if window then
        illustrated(hero, c, school, window)
        window:close()
    else
        listed(hero, c, school)
    end
    return true
end

-- Ctrl and a click on the own officer in its turn.
local function click(e: E.Clicked, r: E.ClickedResult)
    local battle = game.battle
    local stack = if battle and e.ctrl and not battle.placement then battle:at(e.slot) else nil
    local active = if battle then battle.active else nil
    if not stack or not active or active.id ~= stack.id or not Commanders.leads(stack)
        or not stack.awaits or stack.control ~= stack.side then return end
    local hero = assert(stack.owner)
    if study(hero) then
        r.handled = true
        local c = Commanders.of(hero)
        if c then Officers.fit(stack, Officers.profile(hero, c)) end
    end
end

-- The Shield of a Hierophant and the Bloodlust of an Ogre Leader do more for
-- one blow. The number is that of the spell, for the stack under it.
local charge = State.stack("officers.charge") :: State.Saved<W.Stack, C.Spell>
local function charged(stack: W.Stack?, id: C.Spell): boolean
    return stack ~= nil and charge:get(stack) == id and stack:effect(id) > 0
end

local function elemental(battle: W.Battle, side: C.Side, o: Records.Officer, hero: W.Hero)
    local level = o.level
    local factor = if level >= 55 then 25 elseif level >= 50 then 20 elseif level >= 30 then 10 else 5
    local power = o.traits[Records.trait.spell]
    local health = A.percent((30 + factor * level) * o.magic, power)
    if hero.id == C.hero.alamar or hero.id == C.hero.thunar then health = A.percent(health, 3 * level + 122) end
    if hero:wears(C.item.ironfistOfTheOgre) then health += 1000 end
    for _, one in ipairs(battle:stacks(side)) do
        -- The spell lies on those that were called before.
        if one.creature ~= C.creature.airElemental or not one.alive or not one:is(C.trait.summoned)
            or one:effect(spell.summonAirElemental) > 0 then continue end
        one.count = 1
        one.health = math.clamp(health, 1, 1000000)
        one.maxDamage = math.clamp((level + 8) * o.magic * power // 100, 1, 1000000)
        one.minDamage = math.clamp((level + 2) * o.magic * power // 150, 1, 1000000)
        one.speed = 7
        one:affect(spell.summonAirElemental, 99, C.mastery.expert)
        return
    end
end

-- What the class adds to a spell that an officer has just cast.
local hastes = {125, 175, 250, 350, 500}
local function cast(e: E.Ordered, _: E.OrderedResult)
    local stack = e.stack
    if not stack or not Commanders.leads(stack) then return end
    local hero, target = assert(stack.owner), e.target
    local c = Commanders.of(hero)
    if not c then return end
    local o = Officers.profile(hero, c)
    local id, power = stack.spell, o.traits[Records.trait.spell]
    if o.faction == C.faction.conflux and id == spell.summonAirElemental then
        elemental(e.battle, stack.side, o, hero)
    end
    if not target or not target.alive then return end
    local friend = target.side == stack.side
    if friend and ((o.faction == C.faction.rampart and id == spell.shield)
        or (o.faction == C.faction.stronghold and id == spell.bloodLust)) then
        charge:set(target, if target:effect(id) > 0 then id else C.saved.none)
    end
    if o.faction == C.faction.necropolis and friend and id ~= spell.resurrection and id ~= spell.animateDead then
        target:raise(A.percent(Officers.healing[o.magic], power), true)
    elseif o.faction == C.faction.fortress then
        local haste = 0
        for _, limit in ipairs(hastes) do
            if power >= limit then haste += 1 end
        end
        if haste > 0 then target.speed += haste end
    end
end

-- Automatic combat leaves the spells of all such creatures alone.
local function turn(e: E.StackTurn, _: E.StackTurnResult)
    if not e.battle.quick and not e.battle.automatic then return end
    if Commanders.figure(e.stack.creature) and e.stack.casts > 0 then e.stack.casts = 0 end
end

return table.freeze({study = study, click = click, charge = charge, charged = charged, cast = cast, turn = turn})
