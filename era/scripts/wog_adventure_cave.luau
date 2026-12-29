--!strict
--@script 48
--@option 30
-- WoG 30. A cave leads to one to four chambers. Each chamber has six bits:
--
--     5 4   3 2   1 0
--    what  how   0 rogues, 1 hermit, 2 monsters, 3 wonders
--
-- Bit 6 is set when the chamber is cleared. A site keeps the number of
-- chambers in state 0 (0 is a cave without the first day), the chambers in
-- 1 to 4, and in state 5 whether the Troglodytes at the fork are gone.
local api = require("./api")
local actions = require("./visit_actions")
local ids = require("./ids")
local grid = require("./cave_layouts")
local cells = require("./battle_cells")
local say = require("./text_wog_48").say
local m = ids.creature

local goldIcon, gemsIcon, artifactIcon, spellIcon = 6, 5, 8, 9
local highMorale, lowMorale = 14, 16
local cleared = 64

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 57 then r.name = say(130000) end
end

local function found(e: api.SiteStart, r: api.SiteStartResult)
    if e.site ~= 57 then return end
    for chamber = 1, 4 do r.state[chamber] = api.draw(0, 63) end
    r.state[0] = 1 + api.draw(0, 3)
end

type Step = (e: api.Visit, r: api.VisitResult) -> ()
-- Steps of a visit. "memo" keeps the chamber in 0 and what a step must know
-- of the steps before it in the others.
local step = {
    door = 0, doorAnswer = 1, forkAnswer = 2, trogs = 3, trogsBeaten = 4, tunnelAnswer = 5, turn = 6, secondTurn = 7,
    chamber = 8,
    rogueTalk = 10, rogueAnswer = 11, wakeAnswer = 12, rogueFight = 13, rogueWon = 14, survivor = 15,
    survivorAnswer = 16, fate = 17, search = 18, trail = 19, purse = 20, deal = 21, dealAnswer = 22,
    hermit = 30, cureAnswer = 31, lessonAnswer = 32, farewell = 33,
    monsterAnswer = 40, monsterFight = 41, monsterWon = 42, crusaders = 43,
    orb = 50, altarAnswer = 51,
}

local function go(r: api.VisitResult, phase: number, text: string?)
    r.action, r.phase = "again", phase
    if text then r.prompt = text end
end
local function ask(r: api.VisitResult, phase: number, left: number, right: number,
                   text: string, yes: string, no: string)
    r.action, r.phase, r.prompt = "choose", phase, text
    r.pictures[0].kind, r.pictures[0].id = artifactIcon, left
    r.pictures[1].kind, r.pictures[1].id = artifactIcon, right
    r.choices[0], r.choices[1] = yes, no
end
local function icon(r: api.VisitResult, at: number, kind: number, id: number)
    r.pictures[at].kind, r.pictures[at].id = kind, id
end
local function chamber(e: api.Visit): (number, number)
    local at = e.memo[0]
    return at, e.state[at + 1]
end
local function alignment(hero: number): number
    return if hero < 48 then 1 elseif hero < 96 then -1 else 0
end
-- An evil deed. The three texts are for an evil, a neutral and a good hero.
local function misdeed(e: api.Visit, r: api.VisitResult, text: number)
    local side = alignment(e.hero)
    r.prompt = say(text + side + 1)
    if side ~= 0 then
        r.morale = -2 * side
        icon(r, 0, if side < 0 then highMorale else lowMorale, 2)
    end
end

-- The way in -----------------------------------------------------------------

local function pair(first: number, second: number): string
    return say(130047 + 5 * first + second)
end
local function signs(e: api.Visit): (string, string)
    local chambers = e.state[0]
    local function kind(at: number): number return e.state[at] % 4 end
    local left = pair(kind(1), if chambers > 2 then kind(2) else -1)
    local right = pair(kind(if chambers > 2 then 3 else 2), if chambers > 3 then kind(4) else -1)
    -- A fallen sign shows the wrong side on every other row of the map.
    if e.x % 4 == 3 and e.y % 2 == 0 then return right, left end
    return left, right
end
local function fork(e: api.Visit, r: api.VisitResult, head: number)
    local left, right = signs(e)
    local text = say(head)
    if e.x % 4 >= 2 then
        local base = if e.x % 4 == 2 then 130025 else 130027
        text = if left == right then say(base + 1, {Z360 = left}) else say(base, {Z360 = left, Z361 = right})
    end
    ask(r, step.tunnelAnswer, 50, 98, text .. say(130029), say(130030), say(130031))
end

local pockets = {8,14,20,26,37,45,105,107,56,52}

-- The fight has already cleared this chamber. Keep its exact reward with
-- the hero until the next cave visit if the last backpack slot is full.
local function collect(e: api.Visit, r: api.VisitResult, item: number): boolean
    icon(r, 0, artifactIcon, item)
    for slot = 0, 63 do
        if e.items[slot].id < 0 then
            r.personal[7] = 0
            r.prompt, r.artifact, r.stow = say(130122), item, true
            return true
        end
    end
    r.personal[7] = item
    r.prompt = api.translated("wog.30.keep_prize", true) or
        "Your backpack is full. Return to an Adventure Cave with a free slot to collect this artifact."
    return false
end

local steps: {[number]: Step} = {}
steps[step.door] = function(e: api.Visit, r: api.VisitResult)
    if table.find(pockets, e.personal[7]) then
        if collect(e, r, e.personal[7]) then go(r, step.door) end
        return
    end
    if e.state[0] <= 1 then
        ask(r, step.doorAnswer, 53, 98, say(130014), say(130015), say(130016))
    else
        ask(r, step.forkAnswer, 53, 98, say(130018), say(130019), say(130020))
    end
end
steps[step.doorAnswer] = function(e: api.Visit, r: api.VisitResult)
    if e.choice == 1 then r.prompt = say(130017); return end
    go(r, step.chamber)
end
steps[step.forkAnswer] = function(e: api.Visit, r: api.VisitResult)
    if e.choice == 1 then r.prompt = say(130021)
    elseif e.x % 4 == 1 and e.state[5] == 0 then go(r, step.trogs, say(130022))
    else fork(e, r, 130023) end
end
local function fight(r: api.VisitResult, phase: number, unit: number, count: number, layout: number)
    r.action, r.phase, r.enemy, r.quantity, r.severity = "battle", phase, unit, count, layout
end
steps[step.trogs] = function(_: api.Visit, r: api.VisitResult) fight(r, step.trogsBeaten, m.infernalTroglodyte, 70, 1) end
steps[step.trogsBeaten] = function(e: api.Visit, r: api.VisitResult)
    r.state[5] = 1
    fork(e, r, 130024)
end
steps[step.tunnelAnswer] = function(e: api.Visit, r: api.VisitResult)
    if e.choice == 1 then r.prompt = say(130032); return end
    local yes, no = say(130034), say(130037)
    if e.x % 4 >= 2 then
        local left, right = signs(e)
        if e.x % 4 == 2 then
            yes, no = say(130035) .. left .. '"', say(130038) .. right .. '"'
        else
            local both = if left == right then `"{left}"` else `"{left}?" "{right}?"`
            yes, no = say(130036) .. both, say(130039) .. both
        end
    end
    ask(r, step.turn, 38, 128, say(130033), yes, no)
end
steps[step.turn] = function(e: api.Visit, r: api.VisitResult)
    local chambers = e.state[0]
    if chambers == 2 or chambers == 3 and e.choice == 1 then
        r.memo[0] = if chambers == 2 then e.choice else 2
        go(r, step.chamber)
        return
    end
    r.memo[0] = 2 * e.choice
    local text = if chambers == 3 then 130040 else 130043
    ask(r, step.secondTurn, 38, 128, say(text), say(text + 1), say(text + 2))
end
steps[step.secondTurn] = function(e: api.Visit, r: api.VisitResult)
    r.memo[0] = e.memo[0] + e.choice
    go(r, step.chamber)
end

-- Rogues ---------------------------------------------------------------------

local asleep = 5
local booty = {52,53,46,47,48,49,50,51,64,63,65,112,114,111,80,82,81,79,92,93,
               117,116,115,125,126,91,86,88,89,87}

local function target(e: api.RogueTarget, r: api.RogueTargetResult)
    for i = 0, 18 do
        local priority = table.find(booty, e.items[i])
        if priority and priority > r.priority then r.slot, r.priority = i, priority end
    end
end

local function rogues(e: api.Visit, r: api.VisitResult)
    local at, code = chamber(e)
    local mood = api.draw(0, 5)
    if code >= cleared then r.prompt = say(130066); return end
    local friendly, health, company = code // 4 % 4, 0, false
    for i = 0, 6 do
        local troop = e.troops[i]
        if troop.unit >= 0 then health += e.health[troop.unit] * troop.count // 10 end
        if troop.unit == m.rogue then company = true end
    end
    if company then friendly += 1 end
    if health > 200 then friendly += 1 end
    r.memo[1], r.memo[2] = friendly, mood
    local reaction = if mood == asleep then say(130094)
        else say(130093, {Z361 = say(130077 + mood), Z364 = say(130067 + at)})
    go(r, step.rogueTalk, say(130092) .. say(130071 + mood) .. " " .. reaction)
end
steps[step.rogueTalk] = function(e: api.Visit, r: api.VisitResult)
    local friendly, mood = e.memo[1], e.memo[2]
    if mood == asleep then
        ask(r, step.rogueAnswer, 66, 12, say(130099), say(130104), say(130105))
    elseif friendly == 0 then
        ask(r, step.rogueAnswer, 90, 12, say(130095, {Z362 = say(130082 + mood)}), say(130102), say(130101))
    else
        ask(r, step.rogueAnswer, 66, 12, say(130095 + math.min(friendly, 3)),
            say(if friendly == 1 then 130103 else 130100), say(130101))
    end
end
steps[step.rogueAnswer] = function(e: api.Visit, r: api.VisitResult)
    local friendly, mood = e.memo[1], e.memo[2]
    if e.choice == 1 then
        if mood == asleep then misdeed(e, r, 130113) end
        go(r, step.rogueFight)
    elseif mood == asleep then
        ask(r, step.wakeAnswer, 50, 98, say(130108), say(130109), say(130110))
    elseif friendly == 0 then
        r.prompt, r.morale = say(130106), -2
        icon(r, 0, lowMorale, 2)
    else
        go(r, step.deal, say(130107, {Z363 = say(130087 + mood)}))
    end
end
steps[step.wakeAnswer] = function(e: api.Visit, r: api.VisitResult)
    if e.choice == 1 then r.prompt = say(130111); return end
    r.memo[1] = e.memo[1] + 1
    go(r, step.deal, say(130112, {Z364 = say(130067 + e.memo[0])}))
end
steps[step.rogueFight] = function(e: api.Visit, r: api.VisitResult)
    fight(r, step.rogueWon, m.rogue, if e.memo[2] == asleep then 100 else 200, 2)
end
steps[step.rogueWon] = function(e: api.Visit, r: api.VisitResult)
    local at, code = chamber(e)
    r.state[at + 1] = code % cleared + cleared
    go(r, step.survivor)
end
steps[step.survivor] = function(e: api.Visit, r: api.VisitResult)
    r.action, r.phase = "find", step.survivorAnswer
    r.search, r.target, r.pick, r.wrapPick = "obelisk", 0, 7 * e.memo[0], true
end
steps[step.survivorAnswer] = function(e: api.Visit, r: api.VisitResult)
    r.memo[3] = -1
    local chance = api.draw(0, 99)
    if e.found and chance < 50 then
        ask(r, step.fate, 117, 12, say(130116), say(130117), say(130118))
    else
        go(r, step.search)
    end
end
steps[step.fate] = function(e: api.Visit, r: api.VisitResult)
    r.memo[3] = e.choice
    if e.choice == 1 then misdeed(e, r, 130119) end
    go(r, step.search)
end
steps[step.search] = function(e: api.Visit, r: api.VisitResult)
    local luck, item = api.draw(0, 99), pockets[api.draw(0, 9) + 1]
    go(r, step.purse)
    if e.memo[3] == 0 then
        go(r, step.trail, say(130123))
    elseif e.memo[3] == 1 and luck < 25 and alignment(e.hero) ~= 1 then
        collect(e, r, item)
    end
end
steps[step.trail] = function(_: api.Visit, r: api.VisitResult)
    r.job, r.expose, r.look = "trail", 3, 1500
    go(r, step.purse, say(130124))
end
steps[step.purse] = function(e: api.Visit, r: api.VisitResult)
    r.prompt = say(if e.memo[3] == -1 then 130125 else 130126)
    r.payment.change[6] = 100 * api.draw(0, 20) + 2000
    r.payment.change[5] = 3 + api.draw(0, 5)
    icon(r, 0, goldIcon, r.payment.change[6])
    icon(r, 1, gemsIcon, r.payment.change[5])
end

local function price(e: api.Visit, service: number): number
    local fee = ({1350, 7500, 4000, 3000})[service + 1]
    if service == 3 then fee *= 1 + ((table.find(booty, e.loot) or 1) - 1) // 10 end
    local friendly = e.memo[1]
    return if friendly < 2 then fee * 2 elseif friendly == 2 then fee * 3 // 2 else fee
end
steps[step.deal] = function(e: api.Visit, r: api.VisitResult)
    local at, code = chamber(e)
    local service = code // 16 % 4
    if e.personal[5] == e.day and bit32.btest(e.personal[6], 2 ^ at) then
        r.prompt = say(130127 + service)
        return
    end
    local fee = price(e, service)
    local function offer(text: string, yes: number)
        ask(r, step.dealAnswer, 117, 98, text, say(yes), say(yes + 1))
    end
    if service == 0 then
        offer(say(130135, {V620 = fee}), 130136)
    elseif service == 1 then
        if e.mine < 0 then r.prompt = say(130140); return end
        offer(say(130141, {Z360 = say(130170 + e.mineOwner), V625 = fee}), 130142)
    elseif service == 2 then
        local insult = api.draw(0, 3)
        if e.victim < 0 then r.prompt = say(130146); return end
        local he, him = say(130147 + e.victimSex), say(130149 + e.victimSex)
        local strength = e.victimStrength
        local opinion = if strength < 50 then say(130154) elseif strength < 150 then say(130153)
            elseif strength < 250 then say(130152, {Z362 = he, Z363 = him}) else say(130151, {Z362 = he})
        r.memo[2] = insult
        offer(say(130159, {Z361 = e.victimName, Z364 = opinion, Z360 = say(130170 + e.victimOwner), Z363 = him,
                           Z365 = say(130155 + insult), V623 = fee}), 130160)
    else
        if e.thief < 0 then r.prompt = say(130164); return end
        offer(say(130165, {Z361 = e.thiefName, Z360 = e.lootName, V622 = fee}), 130166)
    end
end
steps[step.dealAnswer] = function(e: api.Visit, r: api.VisitResult)
    local at, code = chamber(e)
    local service = code // 16 % 4
    if e.choice == 1 then
        r.prompt = if service == 2 then say(130162, {Z365 = say(130155 + e.memo[2])})
            else say(({130138, 130144, 0, 130168})[service + 1])
        return
    end
    local fee = price(e, service)
    if e.wallet.resources[6] < fee then
        r.prompt = say(130178)
        -- They can like the hero less from now on.
        if api.draw(0, 99) < 50 and code // 4 % 4 > 0 then r.state[at + 1] = code - 4 end
        return
    end
    r.payment.change[6] = -fee
    r.personal[5], r.personal[6] = e.day, bit32.bor(if e.personal[5] == e.day then e.personal[6] else 0, 2 ^ at)
    if service == 0 then
        r.prompt, r.joiner, r.joining = say(130139), m.rogue, 15
    elseif service == 1 then
        r.prompt, r.job = say(130145), "takeMine"
    elseif service == 2 then
        r.prompt, r.job = say(130163, {Z361 = e.victimName}), "attack"
    else
        r.prompt, r.job = say(130169), "steal"
    end
end

-- Hermits --------------------------------------------------------------------

local medicine = {6, 94, 95, 96}

-- The original draws his parting words in every visit, needed or not.
local function dismiss(r: api.VisitResult, text: string?): number
    if text then r.prompt = text end
    return api.draw(0, 5)
end
local function greeting(kind: number): string
    if kind < 10 then return say(130220, {Z361 = say(130214 + kind)}) end
    if kind < 20 then return say(130239, {Z361 = say(130224 + kind)}) end
    return say(if kind == 20 then 130241 else 130243)
end
local function lesson(e: api.Visit, r: api.VisitResult, kind: number)
    local _, code = chamber(e)
    local subject = code // 16 % 4
    local known = e.personal[subject]
    local values = {Z360 = greeting(kind), Z362 = say(130181 + subject)}
    if known >= 3 then dismiss(r, say(130185, values))
    elseif e.personal[4] == e.day then dismiss(r, say(130186, values))
    else
        ask(r, step.lessonAnswer, 88, 98, say(if known == 0 then 130187 else 130188, values), say(130189), say(130190))
    end
end
local function hermit(e: api.Visit, r: api.VisitResult)
    local _, code = chamber(e)
    if code >= cleared then dismiss(r, say(130179)) else go(r, step.hermit, say(130180)) end
end
steps[step.hermit] = function(e: api.Visit, r: api.VisitResult)
    local at, code = chamber(e)
    local need = code // 4 % 4
    if need == 0 then
        lesson(e, r, api.draw(0, 5))
    elseif need == 1 then
        local skill = e.mastery[ids.skill.firstAid]
        local cure = if skill == 3 then 1 else 0
        for i, item in medicine do
            for slot = 0, 18 do
                if cure == 0 and e.worn[slot] == item then cure = i + 1 end
            end
        end
        local ill = {Z361 = say(130221)}
        if cure == 0 then dismiss(r, say(if skill == 0 then 130222 else 130223, ill)); return end
        r.memo[2] = cure
        ask(r, step.cureAnswer, 6, 98, say(130223 + cure, ill), say(130229), say(130230))
    elseif need == 2 then
        local living, hermits, neighbour = 0, 0, ""
        for i = 1, math.max(e.state[0], 1) do
            local kind = e.state[i] % 4
            if e.state[i] < cleared and kind < 3 then
                living += 1
                if kind == 1 then hermits += 1 end
                if kind ~= 1 or hermits > 1 then neighbour = say(130244 + kind) end
            end
        end
        if living > 1 then dismiss(r, say(130240, {Z361 = neighbour})); return end
        r.state[at + 1] = code - 8
        lesson(e, r, 20)
    else
        -- Nothing worn or carried, but for the war machines and the book.
        for slot = 0, 18 do
            if (slot < 13 or slot == 18) and e.worn[slot] >= 0 then dismiss(r, say(130242)); return end
        end
        for item = 0, 63 do
            if e.items[item].id >= 0 then dismiss(r, say(130242)); return end
        end
        lesson(e, r, 30)
    end
end
steps[step.cureAnswer] = function(e: api.Visit, r: api.VisitResult)
    if e.choice == 1 then
        misdeed(e, r, 130231)
        dismiss(r)
        return
    end
    local at, code = chamber(e)
    local cure = e.memo[2]
    if cure > 1 then
        for slot = 0, 18 do
            if e.worn[slot] == medicine[cure - 1] then r.consume[slot] = true; break end
        end
    end
    r.state[at + 1] = code - 4
    lesson(e, r, 9 + cure)
end
steps[step.lessonAnswer] = function(e: api.Visit, r: api.VisitResult)
    local at, code = chamber(e)
    local subject = code // 16 % 4
    local known = e.personal[subject]
    if e.choice == 1 then
        dismiss(r, if known == 0 then say(130191) else say(130192, {Z362 = say(130181 + subject)}))
        return
    end
    r.personal[subject], r.personal[4] = known + 1, e.day
    r.prompt = say(130205 + known, {Z360 = say(130193 + 4 * known + subject)})
    r.memo[2] = dismiss(r)
    if known == 2 then
        r.state[at + 1] = code + cleared
        go(r, step.farewell)
    end
end
steps[step.farewell] = function(e: api.Visit, r: api.VisitResult) r.prompt = say(130208 + e.memo[2]) end

-- Monsters -------------------------------------------------------------------

local enemies = {137,107,79,159,116,65,43,7}
local army = {70,84,56,210,70,77,175,7}
local gold = {5000,7000,8000,3000,9000,5000,4000,5000}
local resource = {3,1,5,4}
local special = {[5] = 0, [6] = 1, [7] = 3, [8] = 2}

local function monsters(e: api.Visit, r: api.VisitResult)
    local _, code = chamber(e)
    local kind = code // 4 % 8
    if code >= cleared then
        r.prompt = say(130248 + kind, {Z360 = say(130247)})
    else
        ask(r, step.monsterAnswer, 50, 98, say(130264, {Z360 = say(130256 + kind)}), say(130265), say(130266))
    end
end
steps[step.monsterAnswer] = function(e: api.Visit, r: api.VisitResult)
    local _, code = chamber(e)
    if e.choice == 1 then r.prompt = say(130267) else go(r, step.monsterFight, say(130268 + code // 4 % 8)) end
end
steps[step.monsterFight] = function(e: api.Visit, r: api.VisitResult)
    local _, code = chamber(e)
    local index = code // 4 % 8 + 1
    local unit = enemies[index]
    -- Without the creatures of WoG there are no Ghosts.
    if unit == m.ghost and not e.expanded then unit = m.wraith end
    fight(r, step.monsterWon, unit, army[index], index + 2 + 10 * (code // 32))
end
steps[step.monsterWon] = function(e: api.Visit, r: api.VisitResult)
    local at, code = chamber(e)
    local index = code // 4 % 8 + 1
    r.state[at + 1] = code + cleared
    r.prompt = say(130276 + index, {Z326 = say(130276)})
    r.payment.change[6] = gold[index]
    icon(r, 0, goldIcon, gold[index])
    if resource[index] then
        r.payment.change[resource[index]] = 5
        icon(r, 1, resource[index], 5)
    else
        r.journal.cargo[special[index]] += 1
    end
    if index == 2 and e.helped then go(r, step.crusaders) end
end
steps[step.crusaders] = function(_: api.Visit, r: api.VisitResult) r.prompt = say(130285) end

-- Wonders --------------------------------------------------------------------

local pool = {41,53,27,43}
local mana = {15,25,10,10}
local cache = {2000,1500,1000,0}
local visions: {"revealHeroes" | "revealTowns" | "hideHeroes" | "hideTowns"} =
    {"revealHeroes", "revealTowns", "hideHeroes", "hideTowns"}

local function wonders(e: api.Visit, r: api.VisitResult)
    local at, code = chamber(e)
    local index, kind = code // 4 % 4, code // 16 % 4
    local bit = 2 ^ index
    if kind == 0 then
        local head = say(130325)
        if bit32.btest(e.journal.pools, bit) then r.prompt = say(130327, {Z326 = head}); return end
        r.journal.pools = bit32.bor(e.journal.pools, bit)
        r.prompt = say(130326, {Z326 = head, Z327 = api.name("spell", pool[index + 1])})
        icon(r, 0, spellIcon, pool[index + 1])
    elseif kind == 1 then
        go(r, step.orb, say(130331 + index, {Z326 = say(130328), Z327 = say(130329), Z328 = say(130330)}))
    elseif kind == 2 then
        local head = {Z326 = say(130335)}
        if code >= cleared then r.prompt = say(130336 + index, head); return end
        r.prompt = say(130340 + index, head)
        r.payment.change[6] = cache[index + 1]
        if index < 3 then icon(r, 0, goldIcon, cache[index + 1]) end
        r.journal.cargo[4 + index] += 1
        r.state[at + 1] = code + cleared
    else
        local cost = mana[index + 1]
        local values = {Z360 = say(130344), Z361 = say(130345 + index),
                        Z362 = say(130349) .. ` {cost} ` .. say(130350)}
        if e.mana < cost then r.prompt = say(130351, values)
        elseif bit32.btest(e.journal.altars, bit) then r.prompt = say(130352, values)
        else
            ask(r, step.altarAnswer, 124, 98, say(130353, values) .. ` {e.mana} ` .. say(130354),
                say(130355), say(130356))
        end
    end
end
steps[step.orb] = function(e: api.Visit, r: api.VisitResult)
    local _, code = chamber(e)
    r.job = visions[code // 4 % 4 + 1]
end
steps[step.altarAnswer] = function(e: api.Visit, r: api.VisitResult)
    if e.choice == 1 then r.prompt = say(130357); return end
    local _, code = chamber(e)
    local index = code // 4 % 4
    r.prompt = say(130358)
    r.mana = e.mana - mana[index + 1]
    r.journal.altars = bit32.bor(e.journal.altars, 2 ^ index)
end

local kinds: {Step} = {rogues, hermit, monsters, wonders}
steps[step.chamber] = function(e: api.Visit, r: api.VisitResult)
    local _, code = chamber(e)
    kinds[code % 4 + 1](e, r)
end

local function visit(e: api.Visit, r: api.VisitResult)
    r.seen, r.closed = true, true
    if e.human then steps[e.phase](e, r) end
end

-- After the visit ------------------------------------------------------------

-- Object, item, price for each and the first of the four texts.
local stalls: {[number]: {number}} = {
    [88] = {0,1000,130292}, [89] = {0,2000,130292}, [90] = {0,3000,130292}, [112] = {2,2000,130297},
    [113] = {1,5000,130301}, [98] = {3,1000,130305}, [95] = {4,2000,130309}, [23] = {5,2000,130313},
    [51] = {6,2000,130317}, [47] = {7,4000,130321},
}
local function enter(e: api.AdventureEnter, r: api.AdventureEnterResult)
    local site = e.visit
    if site.object == 57 then
        if site.human then r.task = "trail" end
        return
    end
    local stall = stalls[site.object]
    if not stall or site.object == 98 and not e.market then return end
    local item, text = stall[1], stall[3]
    local count = e.cargo[item]
    if count <= 0 then return end
    local gold = math.min(2147483647, stall[2] * count)
    if site.wallet.resources[6] > 2147483647 - gold then return end
    r.item, r.cargo, r.payment.change[6] = item, count, gold
    -- Computer heroes sell immediately. Declining a sale leaves the
    -- ordinary visit, including the lesson at a shrine, available.
    if not site.human then return end
    local people = if item == 0 then {Z361 = say(130289 + site.object - 88)} else {}
    r.ask = true
    r.text = say(130296, {Z326 = say(text, people), V600 = gold, Z327 = say(text + 1)})
    r.found, r.declined = say(text + 2, people), say(text + 3, people)
end

-- Every obelisk of the map draws its treasure, but only the one the hero
-- stands at can have a mark. A cave's chamber belongs to one obelisk.
local prizes = {{9,17,22,27,31,38,41,97,69,91}, {56,57,63,65,100,107,59,66,67,92}}
local function dig(e: api.CaveTrail, r: api.CaveTrailResult)
    for obelisk = 1, e.obelisks do
        local mark = 0
        for at = 0, 3 do
            if bit32.btest(e.leads, 2 ^ at) and at * 7 % e.obelisks + 1 == obelisk then mark = 2 ^ at end
        end
        local lie = api.draw(0, 99) < 20
        local first, second = prizes[1][api.draw(0, 9) + 1], prizes[2][api.draw(0, 9) + 1]
        local coins = api.draw(0, 5) * 500 + 2500
        if obelisk == e.here and mark > 0 then
            r.leads = e.leads - mark
            if lie then
                r.prompt = say(130131)
            else
                r.prompt, r.gold, r.prizes[0], r.prizes[1] = say(130132), coins, first, second
            end
        end
    end
end

-- FU752, lines 1043–1067. Every accepted order has a distinct step.
-- A lost battle ends this hero's turn before a later report is read.
local function morning(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "begin" or not e.contracts.active then return end
    local orders = e.contracts
    if e.subject == "summary" then
        if e.weekday == 1 and e.step == 0 then
            r.resolve, r.step = "expire", 1
        else
            r.walk = "heroesThenSummary"
        end
    elseif e.subject == "hero" then
        if orders.buyer > 0 then
            if e.interactive and e.step == 0 then
                r.prompt.kind, r.step = "notice", 1
                r.prompt.text = say(130133, {Z326=e.hero.name, Z327=orders.customer})
                return
            end
            r.resolve, r.step = "ambush", 2
            if e.hero.placed then
                for slot = 0, 6 do
                    if e.army[slot].unit >= 0 and e.army[slot].count > 0 then
                        local battle = r.hero.prize
                        battle.kind, battle.id, battle.amount = "encounter", m.rogue, 210
                        break
                    end
                end
            end
        elseif orders.stolen > 0 then
            if e.interactive and e.step ~= 3 then
                r.prompt.kind, r.step, r.prompt.count = "notice", 3, 1
                r.prompt.text = say(130134, {Z326=e.hero.name, Z327=api.name("artifact", orders.stolen)})
                r.prompt.pictures[0].kind, r.prompt.pictures[0].number = artifactIcon, orders.stolen
            else
                r.resolve = "theft"
            end
        end
    elseif e.subject == "afterHeroes" and orders.mine > 0 then
        if e.interactive and e.step == 0 then
            r.prompt.kind, r.prompt.text, r.step = "notice", say(130013), 1
        else
            r.resolve = "mine"
        end
    end
end

local function notes(e: api.HeroNotes, r: api.HeroNotesResult)
    for i = 0, 3 do if e.lessons[i] >= 3 then r.lines[i] = say(130001 + i) end end
    for i = 0, 7 do if e.cargo[i] > 0 then r.lines[4 + i] = say(130005 + i) end end
end

-- Cell zero on each side stores this round's lessons and altars. A
-- hero spends the second-cast permission only after a real spell.
local counter, steal, venom, forkedArrow, extra = 1, 2, 4, 8, 16

local function powers(e: api.BattleAction, r: api.BattleActionResult)
    local round = e.battle.round
    for side = 0, 1 do
        local book = e.scene.study[side]
        local flags = 0
        if book.lessons[1] >= 3 then flags += counter end
        if book.lessons[3] >= 3 then flags += steal end
        if bit32.btest(book.altars, 1) then flags += venom end
        if bit32.btest(book.altars, 2) then flags += forkedArrow end
        if round == 0 and book.lessons[2] >= 3 then flags += extra end
        local old = if side == 0 then e.left[0] else e.right[0]
        if flags ~= old then
            local write = if side == 0 then r.left[0] else r.right[0]
            write.write, write.value = true, flags
        end

        local group = r.scene.groups[side]
        local pools = round == 0 and book.pools ~= 0
        local vitality = round == 0 and bit32.btest(book.altars, 4)
        local gain = round >= 1 and round <= 20 and bit32.btest(book.altars, 8)
        if not (pools or vitality or gain) then continue end
        if pools then
            for i = 0, 3 do
                if not bit32.btest(book.pools, 2 ^ i) then continue end
                local blessing = group.spells[i]
                blessing.spell, blessing.power, blessing.rank = pool[i + 1], 255, 3
            end
        end
        if gain then group.attack, group.defense, group.speed = 2, 2, 2 end
        for slot = 0, 20 do
            local stack = e.scene.members[side*21 + slot]
            if stack.generation == 0 then continue end
            group.units[slot] = true
            if vitality and stack.tier == 0 and stack.health > 0 and stack.health <= 1073741823 then
                group.health[slot] = 2 * stack.health
            end
        end
    end
end

local function contact(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "contact" or not e.acting or e.battle.placement then return end
    local source, victim = e.impact.source, e.impact.target
    if victim.hp == 0 or source.stack.side < 0 or victim.stack.side < 0 then return end
    local attack = if source.stack.side == 0 then e.left[0] else e.right[0]
    local defend = if victim.stack.side == 0 then e.left[0] else e.right[0]
    if bit32.btest(attack, steal) and (victim.flying or victim.shooting) then
        r.target.ground, r.target.disarm = victim.flying, victim.shooting
        local kind = if victim.flying and victim.shooting then 2 elseif victim.shooting then 1 else 0
        local cue = r.target.cue
        cue.message = say(if victim.stack.count > 1 then "wog.30.voodooLog1" else "wog.30.voodooLog0",
                          {mon = victim.name, abilities = say("wog.30.voodooAbil" .. kind)})
        cue.sound, cue.effect, cue.delay = "SACRIF1.wav", 51, 100
    end
    local unit = victim.stack.unit
    if unit == 124 or (unit >= m.catapult and unit <= m.ammoCart) then return end
    r.target.restoreAnswer = bit32.btest(defend, counter) and victim.retaliations < 5000
end

local function command(e: api.BattleAction, r: api.BattleActionResult)
    local side = e.battle.controller
    if side < 0 then return end
    local flags = if side == 0 then e.left[0] else e.right[0]
    if e.stage == "spent" and e.scene.spent and bit32.btest(flags, extra) then
        local edit = if side == 0 then r.left[0] else r.right[0]
        edit.write, edit.value, r.scene.refresh = true, flags - extra, true
    elseif e.stage == "aimed" and e.spell == ids.spell.magicArrow and bit32.btest(flags, forkedArrow) then
        if e.battle.hex < 0 or e.battle.hex > 186 then return end
        for i = 0, 20 do
            local stack = e.scene.members[(1-side)*21+i]
            if stack.generation > 0 and stack.generation ~= e.target.generation
               and stack.hex >= 0 and stack.hex <= 186 then
                r.scene.echo[i] = true
                r.scene.loan = math.min(100, 32767 - e.scene.mana)
            end
        end
    elseif e.stage == "before" and bit32.btest(flags, venom)
        and (e.order == "melee" or e.order == "shoot") and e.target.generation > 0 then
        local target = e.target.side * 21 + e.target.slot
        if not e.scene.members[target].living then return end
        local poison = r.scene.effects[0]
        poison.op, poison.target, poison.spell, poison.rank, poison.power = "influence", target, 71, 1, 3
    end
end

local function battle(e: api.BattleAction, r: api.BattleActionResult)
    if e.battle.placement then return end
    if e.stage == "round" then powers(e, r); return end
    if e.stage ~= "environment" then command(e, r); return end
    if e.scene.site ~= 57 then return end
    local scene, plan = e.scene, r.scene
    local layout = 1 + (scene.severity - 1) % 10
    local variant, round = scene.severity > 10, e.battle.round
    local n = 0
    local function nextEffect(): api.SceneEffect
        n += 1
        return plan.effects[n-1]
    end
    -- FU785 checks the last surviving stack of this creature.
    local function caster(unit: number): number?
        for i = 41, 21, -1 do
            local stack = scene.members[i]
            if stack.generation > 0 and stack.unit == unit then return i end
        end
        return nil
    end
    if layout == 3 and variant and round >= 1 then
        local archer = caster(m.sharpshooter)
        if not archer then return end
        for _, hex in {63, 148} do
            local wall = nextEffect()
            wall.op, wall.source, wall.hex = "ground", archer, hex
            wall.spell, wall.rank, wall.power = ids.spell.fireWall, 1, 1
        end
    elseif layout == 4 and round <= 1 then
        for i = 21, 41 do
            if scene.members[i].generation == 0 then continue end
            local turn = nextEffect()
            turn.op, turn.target = "activate", i
            for target = 0, 20 do
                if scene.members[target].generation == 0 then continue end
                local stone = nextEffect()
                stone.op, stone.target = "influence", target
                stone.spell, stone.power = 70, 4 - round
            end
            plan.focus, plan.cue.sound, plan.redraw = i, "PARALYZE.wav", true
            break
        end
        if variant and round == 1 then
            local ally = plan.stacks[0]
            ally.unit, ally.count, ally.hex, ally.ally = m.crusader, 30, 1, true
            plan.timing, plan.message = "before", say(130286)
        end
    elseif layout == 6 and variant and round > 0 and round < 5 and scene.expanded then
        local graves = {1, 15, 185, 171}
        local ghost = plan.stacks[0]
        ghost.unit, ghost.count, ghost.hex = m.ghost, 30, graves[round]
        plan.timing, plan.message = "arrival", say(130287)
    elseif layout == 7 then
        local mage = caster(m.archMage)
        if round == 0 then
            if mage then
                local ward = nextEffect()
                ward.op, ward.target, ward.spell, ward.rank, ward.power = "influence", mage, ids.spell.antiMagic, 3, 3
            end
            return
        end
        if round == 1 then
            local sapper = mage or caster(m.goldGolem)
            if sapper then
                for _, hex in {25, 93, 161} do
                    local cut = nextEffect()
                    cut.op, cut.source, cut.hex = "ground", sapper, hex
                    cut.spell, cut.rank, cut.power = ids.spell.removeObstacle, 3, 3
                end
            end
        end
        if not mage then return end
        for i = 0, 20 do
            if scene.members[i].generation == 0 or scene.members[i].hex < 0 then continue end
            local arrow = nextEffect()
            arrow.op, arrow.source, arrow.target = "cast", mage, i
            arrow.spell, arrow.rank, arrow.power = ids.spell.magicArrow, 1, 1
        end
    elseif layout == 8 and variant and round == 1 then
        for i = 0, 20 do
            if not scene.members[i].living then continue end
            local poison = nextEffect()
            poison.op, poison.target, poison.spell, poison.rank, poison.power = "influence", i, 71, 3, 4
        end
        if n > 0 then plan.message = say(130288) end
    end
end

-- Keep each legal starting position before relocating stacks whose
-- second cell would cover another unit, a wall or an invisible column.
local function formation(e: api.BattleDeploy, r: api.BattleDeployResult)
    if e.site ~= 57 or e.severity == 0 then return end
    local layout = 1 + (e.severity - 1) % 10
    if e.stage == "arena" then
        local t = r.terrain
        r.setTerrain = true
        t.cavern, t.noTactics, t.noMachines = true, true, true
        for i, pair in grid.obstacles[layout] do t.walls[i-1].id, t.walls[i-1].hex = pair[1], pair[2] end
        for i = 0, 6 do
            local mirror = layout == 10 and e.slots[i].unit >= 0
            t.guards[i] = math.max(1, if mirror then e.slots[i].count else e.enemies // 7)
        end
        return
    elseif e.stage == "placed" then
        local extras = r.arrivals
        local reinforcements = grid.reinforcements[layout]
        if reinforcements then
            extras.radius = 19
            for i, stack in reinforcements do
                local add = extras.stacks[i-1]
                add.unit, add.count, add.hex = stack[1], stack[2], stack[3]
            end
        end
        if layout == 3 then for i, hex in grid.mines do extras.mines[i-1] = hex end end
        if layout == 8 then for i, hex in grid.sand do extras.sand[i-1] = hex end end
        return
    end
    if e.stage ~= "formation" then return end
    local wanted = grid.formation[layout]
    local taken: {[number]: boolean} = {}
    local plan: {[number]: number} = {}
    for pass = 1, 2 do
        for slot = 0, 13 do
            local stack = e.slots[slot]
            if stack.unit < 0 or plan[slot] then continue end
            local step = if stack.wide then (if slot < 7 then 1 else -1) else 0
            local hex = wanted[slot + 1]
            if pass == 1 and not cells.fits(e, taken, hex, step) then continue end
            if pass == 2 then hex = cells.nearest(e, taken, hex, step) end
            if hex == 0 then return end
            plan[slot] = hex
            taken[hex], taken[hex + step] = true, true
        end
    end
    for slot, hex in plan do r.positions[slot] = hex end
end

local function quote(e: api.AdventureQuote, r: api.AdventureQuoteResult)
    if e.wealthy and e.goods.kind == "chest" then
        r.increase = math.min(e.goods.quantity, e.goods.limit - e.goods.quantity)
    end
end

return {onAdventureQuote=api.at(480,quote), onLandmark=register, onSiteStart=found, onVisit=actions.site(57, visit), onRogueTarget=target, onAdventureEnter=api.at(480,enter),
        onCaveTrail=dig, onTurn=api.at(2700,morning), onHeroNotes=notes, onBattleStrike=api.at(930, contact),
        onBattleAction=api.at(900, battle), onBattleDeploy=api.at(300, formation)}
