--!strict
local E = require("./events")

local skill = table.freeze({
    attack = 0, defense = 1, health = 2, damage = 3, magic = 4, speed = 5,
})
local talent = table.freeze({
    pierce = 0, fear = 1, maximum = 2, freeAttack = 3, shooting = 4,
    unlimited = 5, adjacent = 6, shield = 7, block = 8, twice = 9,
    paralyze = 10, regenerate = 11, stare = 12, charge = 13, flight = 14,
})

-- Talent ids are bit positions in the saved abilities. In a promotion menu
-- they follow the six basic skills.
local function has(bits: number, id: number): boolean
    return bit32.btest(bits, bit32.lshift(1, id))
end

local function unlock(id: number): number
    return 6 + id
end

local function trained(skills: {number}, threshold: number): number
    local count = 0
    for i = 0, #skills - 1 do
        if skills[i] >= threshold then count += 1 end
    end
    return count
end

local function available(e: E.CommanderProgress, choice: number): boolean
    local c = e.npc
    if choice >= 6 then return not has(c.abilities, choice - 6) end
    local rank = c.skills[choice]
    return rank < e.maxRank and (rank > 0 or trained(c.skills, 1) < e.limit)
end

-- The curve returns total XP needed to leave this zero-based level, or
-- zero at the end. A lesson returns one automatic pick, -1 for no skill,
-- or a list in preference order. The computer takes the first legal pick.
export type Curve = (level: number) -> number
export type Lesson = (E.CommanderProgress) -> (number | {number})

local function train(e: E.CommanderProgress, r: E.CommanderProgressResult, curve: Curve, lesson: Lesson, gain: number?)
    local c = e.npc
    if c.status ~= "alive" or e.phase == "equip" then return end
    local function due(level: number, xp: number): boolean
        if level >= e.maxLevel then return false end
        local threshold = curve(level)
        return threshold > 0 and xp >= threshold
    end
    if e.phase == "award" then
        r.action = "credit"
        r.experience = math.clamp(c.experience + (gain or e.earned), 0, 2147483647)
        r.refresh = true
        r.remaining = due(c.level, r.experience)
        return
    end
    if not due(c.level, c.experience) then return end

    local picks = lesson(e)
    if type(picks) == "number" then
        r.learn = if picks >= 0 and available(e, picks) then picks else -1
    else
        local choices: {number} = {}
        for _, pick in ipairs(picks) do
            if available(e, pick) and not table.find(choices, pick) then
                table.insert(choices, pick)
                if #choices == #r.options then break end
            end
        end
        if e.human and e.phase == "train" then
            r.action = "offer"
            r.automatic = due(c.level + 3, c.experience)
            r.offers = #choices
            for i, choice in ipairs(choices) do r.options[i - 1] = choice end
            return
        end
        if e.human and e.choice >= 0 and not table.find(choices, e.choice) then return end
        r.learn = if e.human then e.choice else choices[1] or -1
    end
    r.action = "promote"
    r.remaining = due(c.level + 1, c.experience)
end

-- Tactical battles let computer armies field their commanders too.
local function prepare(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage == "route" and not e.leftHuman and not e.rightHuman and not e.shortcut
        and e.armies and (e.attacker >= 0 or e.defender >= 0) then
        r.route = "play"
    end
end

local function deploy(e: E.BattleDeploy, r: E.BattleDeployResult)
    if e.stage ~= "commander" or e.commanderHex ~= 0 then return end
    local home = if e.side == 0 then 88 else 98
    local best = math.huge
    -- Odd rows sit half a hex to the left. Columns 0 and 16 are walls.
    for hex = 1, 185 do
        local column = hex % 17
        if column == 0 or column == 16 or e.blocked[hex] then continue end
        local row = hex // 17
        local dy = row - home // 17
        local dx = 2 * (column - home % 17) + (home // 17) % 2 - row % 2
        local distance = dx * dx + 3 * dy * dy
        if distance < best then
            best = distance
            r.commanderHex = hex
        end
    end
end

-- Use the same estimate for strategic decisions and the battle profile.
local function worth(e: E.CommanderStats, r: E.CommanderStatsResult): number
    if e.npc.status ~= "alive" then return 0 end
    local offense = r.speed * (if r.ranged then 2 else 1) * r.high * (r.attack + e.heroAttack)
    return math.clamp((offense + r.hp * (r.defense + e.heroDefense)) // 4, 0, 2147483647)
end

local function button(e: E.ScreenControls, r: E.ScreenControlsResult, hint: string)
    if e.screen ~= "hero" or e.room <= r.count then return end
    local p = r.items[r.count]
    r.count += 1
    p.name = "Commander"
    p.sprite = "bttnNPC.def"
    p.hint = hint
    p.x = 316
    p.y = 17
    p.width = 90
    p.height = 40
end

local function open(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen == "hero" and e.button == "Commander" and e.device ~= "keyboard"
        and e.down == (e.device == "right") then
        r.action = "panel"
        r.panel = "commander"
    end
end

return table.freeze({
    skill = skill, talent = talent, has = has, unlock = unlock, trained = trained,
    train = train, prepare = prepare, deploy = deploy, worth = worth, button = button, open = open,
})
