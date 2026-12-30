--!strict
local W = require("../api/world")
local Lines = require("./rank_lines")
local Ranks = require("./stack_ranks")
local Training = require("./troop_training")
local game = W.game

-- What there is to tell about the experience of troops, in the words of WoG.
-- CrExpBon::ShowInfo, crexpo.cpp 4055, prepares the same.

-- Troops with everything that their rank depends on.
export type Sheet = {
    creature: number, lines: Lines.Lines, count: number, points: number, rank: number,
    plan: Training.Schedule, order: number, banners: number,
}
-- A row of the table: one gain of the creature at each rank from 0 to 10.
export type Row = {caption: string, about: string, cells: {string}, now: string}
-- One ability among them. An idle one is still to come.
export type Tile = {frame: number, idle: boolean, text: string, hint: string, story: string}
export type Report = {rows: {Row}, tiles: {Tile}, about: string, banner: string}
local mostTiles = 8

local function say(row: number, values: {string}?): string
    return game:cell("zcrexp.txt", row, 1, values) or ""
end

-- ------------------------------------------------------------- the sheet

local function planOf(creature: number): Training.Schedule?
    local kind = game:creature(creature)
    return if kind then Training.schedule(creature, kind.tier - 1) else nil
end

local function plain(creature: number, count: number, points: number, order: number, banners: number): Sheet?
    local plan = planOf(creature)
    if not plan then return nil end
    return {
        creature = creature, lines = Lines.of(creature), count = math.max(1, count), points = points,
        rank = Training.rankAt(plan, points), plan = plan, order = order, banners = if order > 0 then banners else 0,
    }
end

-- Of a stack in battle, a troop in an army or, without both, of a recruit.
-- Nothing where troops have no ranks.
local function sheet(creature: number, count: number, stack: W.Stack?, troop: W.Troop?): Sheet?
    if stack then
        local f = Ranks.of(stack)
        local plan = if f.rank >= 0 then planOf(f.origin) else nil
        if not plan then return nil end
        return {
            creature = creature, lines = f.lines, count = math.max(1, count), points = Ranks.points:get(stack),
            rank = f.rank, plan = plan, order = f.order, banners = if f.order > 0 then 1 else 0,
        }
    end
    if not Ranks.lasting() then return nil end
    if not troop then return plain(creature, count, 0, 0, 0) end
    return plain(creature, count, Training.experience:get(troop), Training.banner:get(troop), Training.banners:get(troop))
end

-- The same troops after their upgrade, which costs a quarter of the points.
local function upgraded(s: Sheet, creature: number): Sheet?
    return plain(creature, s.count, s.points * 75 // 100, s.order, s.banners)
end

-- What a rank needs. After the last one a stack can still gain a reserve.
local function need(s: Sheet, rank: number): number
    return if rank > 10 then s.plan.most else Training.pointsFor(s.plan, rank)
end

-- How many recruits the stack can take before its rank falls.
local function recruits(count: number, each: number, threshold: number): number
    if threshold == 0 then return 999999 end
    return math.max(0, math.min(2147483647, each * count // threshold) - count)
end

-- ------------------------------------------------------------ the numbers

-- The numbers of a row stand for a value, a share or for yes and no.
type Meaning = "value" | "percent" | "yesNo"

local function value(amount: number, sign: string): string
    local number = tostring(amount)
    if sign == "+" then return (if amount >= 0 then say(99) else "") .. number end
    if sign == "-" then return (if amount >= 0 then say(221) else "") .. number end
    if sign == "%" then return (if amount >= 0 then say(100) else "") .. number .. say(101) end
    if sign == "=" then return say(102) .. number end
    return ""
end

local function spoken(amount: number, sign: string, meaning: Meaning): string
    if meaning == "yesNo" then return say(if amount == 2 then 93 elseif amount == 1 then 94 else 95) end
    return value(amount, if meaning == "percent" then "%" else sign)
end

-- A cell has eight places and ends at the first space.
local function cell(text: string): string
    local stop = string.find(text, "%s")
    return string.sub(text, 1, math.min(8, (stop or #text + 1) - 1))
end

local function cells(line: Lines.Line, speak: (number) -> string): {string}
    local list: {string} = {}
    for rank = 0, 10 do table.insert(list, cell(speak(Lines.at(line, rank)))) end
    return list
end

-- The kinds of gains that differ in nothing but their texts and pictures:
-- kind and detail, the rows of zcrexp.txt with the caption (its hint is the
-- next one), the text of the tile and the long story, the frame in
-- DlgCrExp.def. The frame after it shows the ability before it is there.
type Gain = {kind: string, detail: string, caption: number, tile: number, story: number, frame: number, meaning: Meaning}
local function gain(kind: string, detail: string, caption: number, tile: number?, story: number?, frame: number?, meaning: Meaning?): Gain
    return {
        kind = kind, detail = detail, caption = caption, tile = tile or 0, story = story or 0, frame = frame or 0,
        meaning = meaning or "value",
    }
end
local gains: {Gain} = {
    gain("A", "", 23), gain("D", "", 25), gain("H", "", 27), gain("m", "", 29), gain("M", "", 31), gain("S", "", 33),
    gain("O", "", 35, 237, 365, 1), gain("P", "", 37, 236, 366, 3), gain("F", "", 107, 109, 367, 5, "yesNo"),
    gain("R", "", 110, 238, 368, 7), gain("d", "", 112, 239, 369, 9), gain("W", "", 114, 240, 370, 11),
    gain("g", "", 222, 241, 371, 13), gain("i", "", 116, 118, 372, 15, "yesNo"), gain("o", "", 119, 121, 373, 17, "yesNo"),
    gain("f", "F", 39, 41, 374, 19, "yesNo"), gain("f", "S", 42, 44, 375, 21, "yesNo"),
    gain("f", "B", 45, 47, 376, 23, "yesNo"), gain("f", "L", 48, 50, 377, 25, "yesNo"),
    gain("f", "1", 51, 53, 378, 27, "yesNo"), gain("f", "2", 54, 56, 379, 29, "yesNo"),
    gain("f", "3", 57, 59, 380, 31, "yesNo"), gain("f", "P", 60, 62, 381, 33, "yesNo"),
    gain("f", "E", 63, 65, 382, 35, "yesNo"), gain("f", "I", 66, 68, 383, 37, "yesNo"),
    gain("f", "D", 69, 71, 384, 39, "yesNo"), gain("f", "R", 72, 74, 385, 41, "yesNo"),
    gain("f", "M", 75, 77, 386, 43, "yesNo"), gain("f", "U", 78, 80, 387, 45, "yesNo"),
    gain("f", "A", 81, 83, 388, 47, "yesNo"), gain("f", "G", 84, 86, 389, 49, "yesNo"),
    gain("f", "b", 149, 151, 390, 51, "yesNo"), gain("f", "c", 218, 220, 391, 53, "yesNo"),
    gain("f", "m", 229, 231, 392, 55, "yesNo"), gain("f", "s", 232, 234, 393, 57, "yesNo"),
    gain("f", "f", 243, 245, 394, 59, "yesNo"), gain("f", "r", 246, 248, 395, 61, "yesNo"),
    gain("f", "u", 249, 251, 396, 63, "yesNo"),
    gain("B", "", 88, 90, 397, 65), gain("C", "", 103, 105, 398, 67), gain("e", "", 123, 125, 399, 69),
    gain("b", "", 215, 217, 409, 83), gain("E", "", 252, 254, 410, 85),
}

-- Spells that the creature casts at some odds, and creatures that join it:
-- the caption, the story and the frame.
local casts: {[string]: {number}} = {
    c = {130, 402, 75}, p = {140, 403, 77}, J = {326, 404, 77}, j = {329, 404, 77},
    a = {146, 405, 79}, K = {332, 406, 79}, k = {335, 406, 79},
}
local summons: {[string]: {number}} = {U = {308, 415, 95}, u = {312, 416, 97}, l = {316, 417, 99}}

-- Immunities to spells: the caption, the row that tells whether helpful
-- spells are among them (242 they are, 320 they are not), story and frame.
local wards: {[string]: {number}} = {
    ["6"] = {152, 242, 418, 101}, ["1"] = {152, 320, 419, 101}, ["7"] = {155, 242, 420, 103}, ["2"] = {155, 320, 421, 103},
    ["8"] = {158, 242, 422, 105}, ["3"] = {158, 320, 423, 105}, ["9"] = {161, 242, 424, 107}, ["4"] = {161, 320, 425, 107},
    [":"] = {164, 242, 426, 109}, ["5"] = {164, 320, 427, 109}, C = {167, 0, 428, 111}, R = {170, 0, 429, 113},
    a = {173, 242, 430, 115}, A = {173, 320, 431, 151}, f = {176, 242, 432, 117}, F = {176, 320, 433, 153},
    w = {179, 242, 434, 119}, W = {179, 320, 435, 155}, e = {182, 242, 436, 121}, E = {182, 320, 437, 157},
    L = {185, 0, 438, 123}, ["0"] = {188, 0, 439, 125}, M = {191, 0, 440, 127}, I = {194, 0, 441, 129},
    P = {197, 0, 442, 131}, N = {200, 0, 443, 133}, B = {203, 0, 444, 135}, K = {206, 0, 445, 137},
    H = {209, 0, 446, 139}, S = {212, 0, 447, 141}, O = {266, 0, 448, 143}, D = {269, 0, 449, 145},
    p = {272, 0, 450, 147}, m = {275, 0, 451, 149},
}

local function creatures(id: number): string
    local kind = game:creature(id)
    return if kind then kind.plural else ""
end

local function spellName(id: number): string
    local one = game:spell(id)
    return if one then one.name else ""
end

-- ------------------------------------------------------------ the report

-- `gives` when the hero has room to take a banner back.
local function report(s: Sheet, gives: boolean): Report
    local rows: {Row}, tiles: {Tile} = {}, {}

    local function begin(caption: number): Row
        return {caption = say(caption), about = say(caption + 1), cells = {}, now = ""}
    end
    local function tile(row: Row, text: string, story: number, frame: number, has: boolean)
        if #tiles >= mostTiles then return end
        table.insert(tiles, {
            frame = if has then frame else frame + 1, idle = not has, text = row.caption .. "\n" .. text, hint = row.now,
            story = if story > 0 then say(story) else "",
        })
    end
    local function standing(row: Row, line: Lines.Line, meaning: Meaning)
        local level = Lines.at(line, s.rank)
        local now = if meaning == "yesNo" then say(if level == 2 then 96 elseif level == 1 then 97 else 98)
            else value(level, string.char(line.detail))
        row.now = say(92) .. now .. " [ " .. row.caption .. " ] "
    end
    local function fill(row: Row, line: Lines.Line, meaning: Meaning)
        row.cells = cells(line, function(level: number): string return spoken(level, string.char(line.detail), meaning) end)
    end

    local function add(line: Lines.Line): Row?
        local kind, detail, level = line.kind, line.detail, Lines.at(line, s.rank)
        for _, g in ipairs(gains) do
            if g.kind ~= kind or (g.detail ~= "" and string.byte(g.detail) ~= detail) then continue end
            local row = begin(g.caption)
            fill(row, line, g.meaning)
            standing(row, line, g.meaning)
            if g.tile > 0 then
                tile(row, say(g.tile), g.story, g.frame, if g.meaning == "yesNo" then level == 1 else level ~= 0)
            end
            return row
        end
        local cast, summon = casts[kind], summons[kind]
        if cast then
            local row, what = begin(cast[1]), say(cast[1] + 2) .. spellName(detail)
            if game:spell(detail) then row.now = what .. say(321) .. tostring(level) .. say(101) end
            -- Behind the last tile the original leaves this row without numbers.
            if #tiles < mostTiles then fill(row, line, "percent") end
            tile(row, what, cast[2], cast[3], level ~= 0)
            return row
        elseif summon then
            local row = begin(summon[1])
            fill(row, line, "percent")
            row.now = say(summon[1] + 2)
            tile(row, say(summon[1] + 3) .. creatures(detail), summon[2], summon[3], level ~= 0)
            return row
        elseif kind == "h" then
            -- Above 200 the number stands for less damage. A step is 10%.
            local less = level > 200
            local function percent(n: number): string return value((if n > 200 then 200 - n else n) * 10, "%") end
            local row = begin(126)
            if less then row.about = say(144) end
            row.cells = cells(line, percent)
            row.now = say(129) .. creatures(detail) .. say(324) .. percent(level) .. say(if less then 323 else 322)
            tile(row, say(if less then 145 else 128) .. creatures(detail), 400, 71, level ~= 0)
            return row
        elseif kind == "r" then
            local row = begin(224)
            row.cells = cells(line, function(n: number): string return value(n, "=") end)
            row.now = say(226) .. tostring(detail) .. say(227) .. tostring(level) .. say(228)
            tile(row, row.now, 401, 73, level ~= 0)
            return row
        elseif kind == "s" then
            -- From four on it is a spell of the whole army.
            local row = begin(133)
            row.cells = cells(line, function(n: number): string return say(if n > 3 then 259 + n else 135 + n) end)
            row.now = (if level >= 4 and level <= 6 then say(if level == 4 then 143 elseif level == 5 then 235 else 255)
                else say(139, {say(135 + level)})) .. spellName(detail)
            tile(row, row.now, 407, 81, level ~= 0)
            return row
        elseif kind == "w" then
            -- A kind of immunity that the game does not know has no row.
            local ward = wards[string.char(detail)]
            if not ward then return nil end
            local row = begin(ward[1])
            fill(row, line, "yesNo")
            standing(row, line, "yesNo")
            tile(row, say(ward[1] + 2) .. (if ward[2] > 0 then say(ward[2]) else ""), ward[3], ward[4], level ~= 0)
            return row
        elseif kind == "L" then
            -- From 100 on the detail gives the odds, below the part held off.
            local odds = detail >= 100
            local row = begin(257)
            fill(row, line, "percent")
            row.now = if odds then say(259) .. tostring(detail - 100) .. say(260) else say(261) .. tostring(detail + 1) .. say(262)
            tile(row, row.now, if odds then 411 else 412, if odds then 87 else 89, level ~= 0)
            return row
        elseif kind == "G" then
            local whole = detail == string.byte("=")
            local row = begin(302)
            fill(row, line, if whole then "yesNo" else "percent")
            row.now = say(if whole then 304 else 305)
            tile(row, say(if whole then 306 else 307), if whole then 413 else 414, if whole then 91 else 93, level ~= 0)
            return row
        end
        local meaning: Meaning = if kind == "f" then "yesNo" else "value"
        local row: Row = {caption = say(if kind == "f" then 87 else 91), about = "", cells = {}, now = ""}
        fill(row, line, meaning)
        standing(row, line, meaning)
        return row
    end

    local limit = s.plan.limit
    local share, points = begin(19), begin(21)
    for rank = 0, 10 do
        table.insert(share.cells, cell(tostring(need(s, rank) * 100 // math.max(limit, 1)) .. "%"))
        table.insert(points.cells, cell(tostring(need(s, rank))))
    end
    table.insert(rows, share)
    table.insert(rows, points)
    for _, line in ipairs(s.lines) do
        local row = add(line)
        if row then table.insert(rows, row) end
    end

    local banner = say(362)
    if s.order > 0 then
        local bonus = say(339 + s.order)
        banner = say(364, {bonus})
        if #tiles < mostTiles then
            table.insert(tiles, {frame = 0, idle = false, text = say(if gives then 452 else 453) .. "\n" .. bonus, hint = say(454), story = ""})
        end
    end
    local many, kind = s.count > 1, game:creature(s.creature)
    local name = if not kind then "" elseif many then kind.plural else kind.name
    local about = (if many then tostring(s.count) .. " " else "") .. say(s.rank + 1) .. " " .. name .. say(14)
        .. tostring(s.rank) .. say(if many then 16 else 15) .. tostring(s.points) .. say(17) .. tostring(s.plan.most) .. say(18)
    return {rows = rows, tiles = tiles, about = about, banner = banner}
end

return table.freeze({say = say, sheet = sheet, upgraded = upgraded, need = need, recruits = recruits, report = report})
