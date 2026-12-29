--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Roster = require("./companion_roster")
local Traits = require("./commander_traits")

local maxValue = 2147483647
local gold = C.resource.gold
local monsterPicture = 21

local function rules(e: E.CommanderRules, r: E.CommanderRulesResult)
    if Roster.commanders() ~= G.feature() then return end
    r.enabled = true
    r.enhanced = G.enabled("enhanced_commanders")
    r.guards = true
    r.resurrect = r.enhanced
    r.maxLevel = Traits.maxLevel
    r.maxRank = Traits.maxRank
    -- Older saves can store a faction's free spell as an explicit choice.
    -- Purchased spells survive a change of faction.
    if e.changing and e.selection ~= 0 and (G.provider("careers") ~= nil) then
        r.forgetSpell = not e.purchased
    end
    r.choose = G.enabled("commander_class")
    r.starts = not G.enabled("hire_commanders") and not r.choose
    r.limit = if G.enabled("six_commander_skills")
        then G.measure("limit", 4, { of = "six_commander_skills", low = 4, high = 6 })
        else 4
    if e.starting and r.starts then
        r.startingFaction = e.faction
        if r.enhanced then r.initialAbilities = Traits.innate(r.startingFaction) end
    end
    if r.choose then
        local text = T.commander_class
        r.title = text.title()
        r.automatic = text.automatic()
        r.cancel = text.cancel()
    end
end

-- Map scripts can reduce the initial award. Reverse its bonus as well.
local function paladinTraining(earned: number): number
    local bonus = G.measure("reward", math.abs(earned))
    return if earned < 0 then earned - bonus else earned + bonus
end

local function recruit(e: E.TownCommand, r: E.TownCommandResult)
    if e.origin ~= "commander" or (e.step ~= "start" and e.step ~= "input") then return end
    local n = e.npc
    if n.status == "alive" or Roster.commanders() ~= G.feature() then return end

    local offer = r.offer
    local prompt = offer.prompt
    r.action = "offer"
    prompt.kind = "notice"
    prompt.count = 1
    local hiring = n.status == "absent"
    local guild = math.min(n.level // 10, 3)
    if not hiring and n.mage < guild then
        prompt.text = n.guild[guild - 1]
        prompt.pictures[0].kind = monsterPicture
        prompt.pictures[0].number = C.creature.paladinA + n.faction
        return
    end

    local text = T.commanders
    local cost = if hiring then 1000 else G.measure("cost", 0, { level = n.level + 1 })
    prompt.pictures[0].kind = gold
    prompt.pictures[0].number = cost
    if e.wallet.resources[gold] < cost then
        prompt.text = if hiring then text.needHireGold({ gold = cost }) else text.needRevivalGold({ gold = cost })
        return
    end

    prompt.kind = "question"
    r.payment.change[gold] = -cost
    if not hiring then
        offer.operation = "revive"
        prompt.text = if cost > 0 then text.revive({ gold = cost }) else text.freeRevival()
        local icon = prompt.pictures[if cost > 0 then 1 else 0]
        icon.kind = monsterPicture
        icon.number = C.creature.paladinA + n.faction
        prompt.count = if cost > 0 then 2 else 1
        return
    end

    -- The class menu returns to the same offer. Use the accepted class for
    -- both the starting talent and any experience granted by the map.
    prompt.text = text.hire({ gold = cost })
    offer.operation = "hire"
    offer.faction = if n.choice >= 0 and n.choice < 9 then n.choice
        elseif n.enhanced and not n.select then e.city.faction else n.faction
    offer.abilities = bit32.bor(n.bonus, if n.enhanced then Traits.innate(offer.faction) else 0)
    if bit32.btest(n.mapRules, 128) then
        offer.experience = if offer.faction == Traits.class.paladin
            then math.clamp(paladinTraining(5000), 0, maxValue) else 5000
    end
end

local function due(level: number, experience: number, maximum: number): boolean
    local threshold = Traits.nextLevel(level)
    return level < maximum and threshold > 0 and experience >= threshold
end

local function credit(e: E.CommanderProgress, r: E.CommanderProgressResult)
    local c = e.npc
    local classes = (G.provider("careers") ~= nil)
    local gain = e.earned
    if c.faction == Traits.class.paladin and (e.initial or not classes) then
        gain = paladinTraining(gain)
    end
    r.action = "credit"
    r.experience = math.clamp(c.experience + gain, 0, maxValue)
    r.refresh = true
    r.remaining = due(c.level, r.experience, e.maxLevel)
    if c.spoils and c.faction == Traits.class.brute then
        r.consume = true
        if not classes then r.gold = math.max(0, gain // 2) end
    end
end

-- Fill empty slots in backpack order. A copy already selected for another
-- slot counts as worn when the next backpack entry is considered.
local function equip(e: E.CommanderProgress, r: E.CommanderProgressResult)
    local taken: {[number]: boolean} = {}
    local nextSlot = 0
    for i = 0, #e.pack - 1 do
        local item = e.pack[i]
        if item < C.item.axeOfSmashing or item > C.item.slavasRingOfPower
            or taken[item] or Traits.wearing(e.npc, item) then continue end
        while nextSlot < #e.npc.equipment and e.npc.equipment[nextSlot] >= 0 do nextSlot += 1 end
        if nextSlot == #e.npc.equipment then break end
        r.action = "equip"
        r.equip[nextSlot] = i
        taken[item] = true
        nextSlot += 1
    end
end

-- Automatic basic skill choices by hero class, in Attack, Defense,
-- Health, Damage, Magic and Speed order.
local weights = {
    {5, 15, 20, 5, 35, 20}, {13, 35, 5, 20, 7, 20},
    {13, 5, 20, 20, 35, 7}, {35, 13, 7, 20, 5, 20},
    {10, 5, 20, 20, 15, 30}, {30, 15, 35, 10, 5, 5},
    {20, 13, 5, 35, 7, 20}, {10, 15, 30, 20, 5, 20},
    {15, 10, 10, 5, 20, 40}, {5, 10, 15, 20, 10, 40},
    {5, 9, 30, 18, 25, 13}, {20, 5, 20, 30, 10, 15},
    {5, 25, 5, 5, 25, 35}, {20, 15, 10, 5, 30, 20},
    {35, 5, 15, 5, 10, 30}, {35, 30, 5, 5, 10, 15},
    {15, 10, 20, 30, 5, 20}, {30, 20, 20, 15, 5, 10},
}

local function promote(e: E.CommanderProgress, r: E.CommanderProgressResult)
    local c = e.npc
    if c.status ~= "alive" or Roster.commanders() ~= G.feature() then return end
    r.learn = -1
    if e.phase == "equip" then
        equip(e, r)
        return
    end
    if e.phase == "award" then
        if e.initial and e.earned == 0 then return end
        credit(e, r)
        return
    end
    if not due(c.level, c.experience, e.maxLevel) then return end

    local known = Traits.trained(c.skills, 1)
    local advanced = Traits.trained(c.skills, 2)
    local weight = weights[e.archetype + 1] or weights[2 * c.faction + 1]
    local choices: {number} = {}
    local total = 0
    for i = 0, #c.skills - 1 do
        local rank = c.skills[i]
        if rank >= e.maxRank then continue end
        local allowed = if rank == 0 then known < e.limit
            elseif rank < 4 then known > rank else rank == 4 and advanced >= 4
        if allowed then
            table.insert(choices, i)
            total += weight[i + 1]
        end
    end

    -- A pair at fourth rank unlocks one talent. The AI prefers the first
    -- unlocked talent even if six skills already fill the player's menu.
    local first = -1
    local id = 0
    for a = 0, 4 do
        for b = a + 1, 5 do
            if c.skills[a] >= 4 and c.skills[b] >= 4 and not Traits.has(c.abilities, id) then
                if first < 0 then first = 6 + id end
                if #choices < 6 then table.insert(choices, 6 + id) end
            end
            id += 1
        end
    end

    if e.human and e.phase == "train" then
        r.action = "offer"
        r.automatic = due(c.level + 3, c.experience, e.maxLevel)
        r.offers = #choices
        for i, choice in ipairs(choices) do r.options[i - 1] = choice end
        return
    end
    if e.human then
        if e.phase ~= "answer" or (e.choice >= 0 and not table.find(choices, e.choice)) then return end
        r.learn = e.choice
    elseif first >= 0 then
        r.learn = first
    elseif total > 0 then
        local roll = G.roll(1, total)
        for _, choice in ipairs(choices) do
            roll -= weight[choice + 1]
            if roll <= 0 then
                r.learn = choice
                break
            end
        end
    end
    r.action = "promote"
    r.resistance = r.learn == Traits.stat.magic and c.resistanceRank < e.maxRank
    r.remaining = due(c.level + 1, c.experience, e.maxLevel)
end

return table.freeze({ rules = rules, recruit = recruit, promote = promote })
