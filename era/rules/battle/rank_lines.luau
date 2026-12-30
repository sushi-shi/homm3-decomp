--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local W = require("../api/world")
local game, unit = W.game, C.creature

-- What troops gain with experience: the table crexpbon.txt of WoG. A line
-- has a kind, a detail and a level for each rank from 0 to 10. The detail is
-- the byte of a sign or a letter, or the number of a spell or a creature.
--
--     Mon  B  Mod   R0 R1 R2 ... R10
--     -8   H  %      0  5 10      50     everybody: 5% health for each rank
--     -1   A  +      0  0  1       3     first tier
--     139  c  #45    0  0  5      20     Peasants cast spell 45 when they hit
export type Line = {kind: string, detail: number, level: {number}}
export type Lines = {Line}

local sheet, most = "crexpbon.txt", 14
-- Kinds that change a plain number. A creature has one line of each.
local numbers = "ADHmMS"

local function at(line: Line, rank: number): number
    return line.level[rank + 1]
end

local function whole(text: string?): number
    local _, _, digits = string.find(text or "", "^%s*([%+%-]?%d+)")
    return tonumber(digits) or 0
end

local function plain(kind: string, detail: number, level: number): Line
    return {kind = kind, detail = detail, level = table.create(11, level)}
end

local function copy(line: Line): Line
    return {kind = line.kind, detail = line.detail, level = table.clone(line.level)}
end

local function find(lines: Lines, kind: string): number?
    for i, line in ipairs(lines) do
        if line.kind == kind then return i end
    end
    return nil
end

-- Only # introduces a number. The Paladin's "140" counts as the letter 1.
local function read(row: number): Line?
    local kind = string.sub(game:cell(sheet, row, 1) or "", 1, 1)
    if kind == "" or kind == " " or kind == "\t" or not game:cell(sheet, row, 13) then return nil end
    local sign = game:cell(sheet, row, 2) or ""
    local detail = if string.sub(sign, 1, 1) == "#" then whole(string.sub(sign, 2)) % 256 else string.byte(sign) or 0
    local line = plain(kind, detail, 0)
    for rank = 0, 10 do line.level[rank + 1] = whole(game:cell(sheet, row, 3 + rank)) % 256 end
    return line
end

-- ------------------------------------------- what other options change

local function metamorph(lines: Lines)
    local function replace(oldKind: string, oldDetail: number, kind: string, detail: number, base: number)
        local new = plain(kind, detail, 0)
        for rank = 1, 10 do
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
    replace("a", 10, "W", string.byte("+"), 0)
    replace("p", 67, "r", 75, 30)
end

-- Class summons are handled by their own combat rules, so the sheet must
-- never cast the same summons again.
local function withoutSummons(lines: Lines)
    for i = #lines, 1, -1 do
        local line = lines[i]
        if line.detail >= 66 and line.detail <= 69 and string.find("Jacjps", line.kind, 1, true) then table.remove(lines, i) end
    end
end

-- Veterans curse instead of casting area spells. Cyclopes lose the penalty
-- of shooters in close combat.
local function curses(id: number, lines: Lines)
    local cyclops = id == unit.cyclops or id == unit.cyclopsKing
    local sorrow = id == unit.lich or id == unit.powerLich or id == unit.nightmare
    local after = id == unit.hellSteed
    if not cyclops and not sorrow and not after and id ~= unit.magog then return end
    local earthquake, fireball, deathRipple = 14, 21, 24
    for i, line in ipairs(lines) do
        if (line.kind ~= "a" and line.kind ~= "p")
            or (line.detail ~= deathRipple and line.detail ~= fireball and line.detail ~= earthquake) then continue end
        if cyclops then
            local unlock = G.measure("limit", 0, {of = "veteran_curses", high = 11})
            local new = plain("f", string.byte("E"), 0)
            for rank = 0, 10 do new.level[rank + 1] = if rank >= unlock then 1 else 0 end
            lines[i] = new
        elseif (line.kind == "a") == after then
            local new = plain(if after then "K" else "J", if sorrow then 50 else 42, 0)
            for rank = 0, 10 do
                new.level[rank + 1] = G.measure("chance", 0, {of = "veteran_curses", rank = rank}) // 100
            end
            lines[i] = new
        end
    end
end

-- ----------------------------------------------------------- the table

local shared: {[number]: Lines}? = nil   -- -8 for everybody, -1 to -7 for a tier
local own: {[number]: Lines} = {}        -- the rows of single creatures, in order
local finished: {[number]: Lines} = {}

local function load(): {[number]: Lines}
    if shared then return shared end
    local common: {[number]: Lines} = {}
    local row = 1
    while true do
        local owner = game:cell(sheet, row, 0)
        if not owner then break end
        local line, id = read(row), whole(owner)
        row += 1
        if not line or id < -8 then continue end
        local into = if id < 0 then common else own
        local lines = into[id] or {}
        into[id] = lines
        if id >= 0 or #lines < most then table.insert(lines, line) end
    end
    shared = common
    return common
end

-- The lines of a tier come first, then those of everybody, then the
-- creature's own. Each creature has fourteen lines at most.
local function of(id: number): Lines
    local ready = finished[id]
    if ready then return ready end
    local common, lines = load(), {} :: Lines
    local creature = game:creature(id) or game:machine(id)
    local tier = if creature then creature.tier else 0
    for _, group in ipairs({if tier >= 1 and tier <= 7 then -tier else 0, -8}) do
        for _, line in ipairs(common[group] or {}) do
            if not find(lines, line.kind) and #lines < most then table.insert(lines, copy(line)) end
        end
    end
    for _, line in ipairs(own[id] or {}) do
        local known = if string.find(numbers, line.kind, 1, true) then find(lines, line.kind) else nil
        if known then lines[known] = copy(line) elseif #lines < most then table.insert(lines, copy(line)) end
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
            table.insert(lines, plain("w", string.byte("S"), 1))
        end
    end
    if not basic and G.enabled("veteran_curses") then curses(id, lines) end
    finished[id] = lines
    return lines
end

local function has(lines: Lines, kind: string, detail: number): boolean
    for _, line in ipairs(lines) do
        if line.kind == kind and line.detail == detail then return true end
    end
    return false
end

-- Without the file ranks give plain bonuses.
local function present(): boolean
    return game:cell(sheet, 1, 0) ~= nil
end

-- ------------------------------------------------------ reading a line

-- The table stores single-precision intermediate values, including the
-- half point added by a percentage operator. Truncate only at the use site.
local function modify(value: number, line: Line, rank: number): number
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

local function rate(lines: Lines, rank: number, kind: string, value: number): number
    value = N.single(value)
    for _, line in ipairs(lines) do
        if line.kind == kind then value = modify(value, line, rank) end
    end
    return value
end

local function flag(lines: Lines, rank: number, letter: string): number
    local detail = string.byte(letter)
    for i = #lines, 1, -1 do
        if lines[i].kind == "f" and lines[i].detail == detail then return at(lines[i], rank) end
    end
    return 0
end

-- The window of a stack's experience is still drawn by the engine and asks
-- for the finished lines of every creature.
local function show(e: E.CreatureRanks, r: E.CreatureRanksResult)
    for i, line in ipairs(of(e.unit)) do
        local row = r.rows[i - 1]
        row.kind = string.byte(line.kind)
        row.detail = line.detail
        for rank = 0, 10 do row.level[rank] = at(line, rank) end
    end
end

return table.freeze({
    most = most, at = at, plain = plain, of = of, has = has, present = present,
    modify = modify, truncate = truncate, rate = rate, flag = flag, show = show,
})
