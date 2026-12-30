--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local N = require("../api/numbers")
local W = require("../api/world")
local Training = require("./troop_training")
local game, unit = W.game, C.creature

-- What troops gain with experience: the table crexpbon.txt of WoG. A line
-- has a kind, a detail and a level for each rank from 0 to 10. The detail is
-- the byte of a sign or a letter, or the number of a spell or a creature.
--
--     Mon  B  Mod   R0 R1 R2 ... R10
--     -8   H  %      0  5 10      50     everybody: 5% health for each rank
--     -1   A  +      0  0  1       3     first tier
--     139  c  #45    0  0  5      20     Peasants cast spell 45 when they hit
--
-- What a detail or a level is depends on the kind. Say it where a line of a
-- known kind is written or read: `10 :: C.Spell`, `1 :: Grant`.
export type Line = {kind: string, detail: number, level: {C.Amount}}
export type Lines = {Line}

local sheet, most = "crexpbon.txt", 14

-- The columns of the table. The other ranks stand between the first and the last.
type Column = number
local column = table.freeze({owner = 0, kind = 1, detail = 2, firstRank = 3, lastRank = 13, remark = 14})

-- Its rows: first the names of the columns, then the lines.
type Record = number
local record = table.freeze({heading = 0, first = 1})

-- Whose line it is, if not that of a single creature. Those have their number.
type Owner = number
local owner = table.freeze({
    everybody = -8, seventhTier = -7, sixthTier = -6, fifthTier = -5, fourthTier = -4, thirdTier = -3, secondTier = -2,
    firstTier = -1, none = 0,
})

-- The plain numbers of a stack that a line can change. They are saved in this
-- order, which is not that of `C.stat`.
export type Figure = number
local figure = table.freeze({
    health = 1, attack = 2, defense = 3, minDamage = 4, maxDamage = 5, speed = 6, shots = 7, casts = 8, replies = 9,
})

-- What a line about an ability (f) or a ward (w) says at a rank. Without a
-- setting the creature stays as it is by its nature.
export type Grant = number
local grant = table.freeze({no = 0, yes = 1, unset = 2})

-- How well an enchantment (s) is cast on the stack at a rank. From `army` on it
-- is an expert spell on all of its side, which everybody may resist with
-- `armyMayResist` and everybody but the stack itself with `othersMayResist`.
export type Enchantment = number
local enchantment = table.freeze({
    none = 0, basic = 1, advanced = 2, expert = 3, army = 4, armyMayResist = 5, othersMayResist = 6,
})

-- Kinds that change a plain number. A creature has one line of each.
local numbers = "ADHmMS"

local function at(line: Line, rank: Training.Grade): C.Amount
    return line.level[rank + 1]
end

local function whole(text: string?): number
    local _, _, digits = string.find(text or "", "^%s*([%+%-]?%d+)")
    return tonumber(digits) or 0
end

local function plain(kind: string, detail: number, level: C.Amount): Line
    return {kind = kind, detail = detail, level = table.create(11, level)}
end

local function find(lines: Lines, kind: string): number?
    for i, line in ipairs(lines) do
        if line.kind == kind then return i end
    end
    return nil
end

-- Only # introduces a number. The Paladin's "140" counts as the letter 1.
local function read(row: number): Line?
    local kind = string.sub(game:cell(sheet, row, column.kind :: Column) or "", 1, 1)
    if kind == "" or kind == " " or kind == "\t" or not game:cell(sheet, row, column.lastRank :: Column) then return nil end
    local sign = game:cell(sheet, row, column.detail :: Column) or ""
    local detail: C.Amount = if string.sub(sign, 1, 1) == "#" then whole(string.sub(sign, 2)) % 256 else string.byte(sign) or 0
    local line = plain(kind, detail, 0)
    for rank: Training.Grade = Training.grade.basic, Training.grade.ace do line.level[rank + 1] = whole(game:cell(sheet, row, column.firstRank :: Column + rank)) % 256 end
    return line
end

-- ------------------------------------------- what other options change

local function metamorph(lines: Lines)
    local function replace(oldKind: string, oldDetail: number, kind: string, detail: number, base: C.Amount)
        local new = plain(kind, detail, 0)
        for rank: Training.Grade = Training.grade.novice, Training.grade.ace do
            new.level[rank + 1] = G.measure("power", base, {of = "metamorphs", rank = rank, high = 255})
        end
        for i, line in ipairs(lines) do
            if line.kind == oldKind and line.detail == oldDetail then
                lines[i] = new
                return
            end
        end
        if #lines < most then table.insert(lines, new) end
    end
    replace("a", C.spell.quicksand :: C.Spell, "W", string.byte("+"), 0)
    replace("p", C.spell.summonEarthElemental :: C.Spell, "r", 75 :: C.Amount, 30)
end

-- Class summons are handled by their own combat rules, so the sheet must
-- never cast the same summons again.
local function withoutSummons(lines: Lines)
    for i = #lines, 1, -1 do
        local line = lines[i]
        if line.detail :: C.Spell >= C.spell.summonFireElemental and line.detail :: C.Spell <= C.spell.summonAirElemental
            and string.find("Jacjps", line.kind, 1, true) then table.remove(lines, i) end
    end
end

-- Veterans curse instead of casting area spells. Cyclopes lose the penalty
-- of shooters in close combat.
local function curses(id: number, lines: Lines)
    local cyclops = id == unit.cyclops or id == unit.cyclopsLord
    local sorrow = id == unit.lich or id == unit.powerLich or id == unit.nightmare
    local after = id == unit.hellSteed
    if not cyclops and not sorrow and not after and id ~= unit.magog then return end
    local earthquake, fireball, deathRipple = C.spell.earthquake, C.spell.spontaneousCombustion, C.spell.deathRipple
    for i, line in ipairs(lines) do
        if (line.kind ~= "a" and line.kind ~= "p")
            or (line.detail :: C.Spell ~= deathRipple and line.detail :: C.Spell ~= fireball
                and line.detail :: C.Spell ~= earthquake) then continue end
        if cyclops then
            local unlock = G.measure("limit", 0, {of = "veteran_curses", high = 11})
            local new = plain("f", string.byte("E"), 0)
            for rank: Training.Grade = Training.grade.basic, Training.grade.ace do new.level[rank + 1] = if rank >= unlock then grant.yes :: Grant else grant.no :: Grant end
            lines[i] = new
        elseif (line.kind == "a") == after then
            local new = plain(if after then "K" else "J", if sorrow then C.spell.sorrow :: C.Spell else C.spell.curse :: C.Spell, 0)
            for rank: Training.Grade = Training.grade.basic, Training.grade.ace do
                new.level[rank + 1] = G.measure("chance", 0, {of = "veteran_curses", rank = rank}) // 100
            end
            lines[i] = new
        end
    end
end

-- ----------------------------------------------------------- the table

-- The rows of the table by their owner. Reading a row can wait until its
-- creature is there.
type Index = {[string]: {number}}
local function index(): Index
    local rows: Index = {}
    local row: Record = record.first
    while true do
        local owner = game:cell(sheet, row, column.owner :: Column)
        if not owner then return rows end
        local id = tostring(whole(owner))
        local list = rows[id] or {}
        rows[id] = list
        table.insert(list, row)
        row += 1
    end
end

local function rowsOf(id: number): Lines
    local lines: Lines = {}
    for _, row in ipairs(G.keep("rank_lines", index)[tostring(id)] or {}) do
        local line = read(row)
        if line then table.insert(lines, line) end
    end
    return lines
end

-- The lines of a tier come first, then those of everybody, then the
-- creature's own. Each creature has fourteen lines at most.
local function build(id: number): Lines
    local lines: Lines = {}
    local creature = game:creature(id) or game:machine(id)
    local tier = if creature then creature.tier else 0
    for _, group: Owner in ipairs({if tier >= 1 and tier <= 7 then -tier else owner.none, owner.everybody}) do
        if group == owner.none then continue end
        for _, line in ipairs(rowsOf(group)) do
            if not find(lines, line.kind) and #lines < most then table.insert(lines, line) end
        end
    end
    for _, line in ipairs(rowsOf(id)) do
        local known = if string.find(numbers, line.kind, 1, true) then find(lines, line.kind) else nil
        if known then lines[known] = line elseif #lines < most then table.insert(lines, line) end
    end
    local basic = G.enabled("basic_ranks")
    if not basic and id == unit.earthMessenger and G.enabled("metamorphs") then metamorph(lines) end
    if basic then
        for i = #lines, 1, -1 do
            if not string.find(numbers, lines[i].kind, 1, true) then table.remove(lines, i) end
        end
    elseif G.enabled("advanced_classes") then
        withoutSummons(lines)
    end
    -- Two species have at every rank what others learn.
    if G.enabled("enhanced_monsters") and #lines < most then
        if id == unit.ancientBehemoth or id == unit.ghostBehemoth then
            table.insert(lines, plain("b", string.byte("="), 40))
        elseif id == unit.nomad then
            table.insert(lines, plain("w", string.byte("S"), grant.yes :: Grant))
        end
    end
    if not basic and G.enabled("veteran_curses") then curses(id, lines) end
    return lines
end

local function of(id: number): Lines
    return G.keep("rank_lines." .. tostring(id), function(): Lines return build(id) end)
end

local function has(lines: Lines, kind: string, detail: number): boolean
    for _, line in ipairs(lines) do
        if line.kind == kind and line.detail == detail then return true end
    end
    return false
end

-- Without the file ranks give plain bonuses.
local function present(): boolean
    return game:cell(sheet, record.first :: Record, column.owner :: Column) ~= nil
end

-- ------------------------------------------------------ reading a line

-- The table stores single-precision intermediate values, including the
-- half point added by a percentage operator. Truncate only at the use site.
local function modify(value: number, line: Line, rank: Training.Grade): number
    local sign, amount = string.char(line.detail), at(line, rank)
    if sign == "+" then return N.single(value + amount) end
    if sign == "-" then return N.single(value - amount) end
    if sign == "%" then return N.single(value + value * amount / 100 + 0.5) end
    if sign == "=" then return amount end
    return value
end

local function truncate(value: number): number
    local result = math.modf(value)
    return math.clamp(result, -2147483648, 2147483647)
end

local function rate(lines: Lines, rank: Training.Grade, kind: string, value: number): number
    value = N.single(value)
    for _, line in ipairs(lines) do
        if line.kind == kind then value = modify(value, line, rank) end
    end
    return value
end

local function flag(lines: Lines, rank: Training.Grade, letter: string): Grant
    local detail = string.byte(letter)
    for i = #lines, 1, -1 do
        if lines[i].kind == "f" and lines[i].detail == detail then return at(lines[i], rank) end
    end
    return grant.no
end

return table.freeze({
    figure = figure, grant = grant, enchantment = enchantment,
    most = most, at = at, plain = plain, of = of, has = has, present = present,
    modify = modify, truncate = truncate, rate = rate, flag = flag,
})
