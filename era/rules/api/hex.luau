--!strict
-- The hexes of the battlefield: 11 rows of 17, numbered from the top left.
-- The first and the last column of a row are margins where nobody stands.
--
--       northwest  northeast            rows 0, 2, 4 ...   . . . . .
--     west     hex     east             rows 1, 3, 5 ...  . . . . .
--       southwest  southeast
export type Direction = number
local direction = table.freeze({northeast = 0, east = 1, southeast = 2, southwest = 3, west = 4, northwest = 5})
-- The same by themselves, for a function that calls its own argument `direction`.
local northeast, east, southeast = direction.northeast, direction.east, direction.southeast
local southwest, west, northwest = direction.southwest, direction.west, direction.northwest

local columns, rows = 17, 11
local cells = columns * rows

local function column(hex: number): number
    return hex % columns
end

local function row(hex: number): number
    return hex // columns
end

-- A hex a stack can stand on.
local function valid(hex: number): boolean
    return hex >= 0 and hex < cells and hex % columns > 0 and hex % columns < columns - 1
end

-- The next hex in a direction, or nothing at the edge of the field.
local function neighbor(hex: number, direction: Direction): number?
    local right = if row(hex) % 2 == 1 then 0 else 1
    local up, down = hex - columns + right, hex + columns + right
    local next = if direction == northeast then up elseif direction == east then hex + 1
        elseif direction == southeast then down elseif direction == southwest then down - 1
        elseif direction == west then hex - 1 else up - 1
    return if valid(next) then next else nil
end

-- Clockwise from the northeast, without those off the field.
local function neighbors(hex: number): {number}
    local found: {number} = {}
    for direction = northeast, northwest do
        local next = neighbor(hex, direction)
        if next then table.insert(found, next) end
    end
    return found
end

-- The staggered rows become two diagonal axes. A step east or west
-- changes both, so steps along both axes in one sense are shared.
local function distance(from: number, to: number): number
    local fx, fy, tx, ty = column(from), row(from), column(to), row(to)
    local a = (tx - (ty + 1) // 2) - (fx - (fy + 1) // 2)
    local b = (tx + ty // 2) - (fx + fy // 2)
    if (a < 0) == (b < 0) then return math.max(math.abs(a), math.abs(b)) end
    return math.abs(a) + math.abs(b)
end

-- The distance between two stacks. A wide one counts from its nearer hex.
type Place = {read hex: number, read front: number}
local function gap(a: Place, b: Place): number
    return math.min(distance(a.hex, b.hex), distance(a.hex, b.front),
        distance(a.front, b.hex), distance(a.front, b.front))
end

-- The direction closest to the line between two hexes. Straight up or down
-- lies between two of them, and `right` says which one is taken.
local function toward(from: number, to: number, right: boolean): Direction
    local fy, ty = row(from), row(to)
    local dy = ty - fy
    -- Half hexes, since every other row is shifted by one.
    local dx = 2 * (column(to) - column(from)) + fy % 2 - ty % 2
    local eastward = dx > 0 or (dx == 0 and right)
    if math.abs(dx) >= 3 * math.abs(dy) then return if eastward then east else west end
    if dy < 0 then return if eastward then northeast else northwest end
    return if eastward then southeast else southwest
end

-- Every hex at most `radius` steps away, itself included, in reading order.
local function within(hex: number, radius: number): {number}
    local found: {number} = {}
    for other = 0, cells - 1 do
        if valid(other) and distance(hex, other) <= radius then table.insert(found, other) end
    end
    return found
end

-- The open hex nearest to another one, such as a place for a stack that
-- joins a side. Nothing when none is open.
local function nearest(hex: number, open: (number) -> boolean): number?
    local best: number?, least = nil, math.huge
    for other = 0, cells - 1 do
        if not valid(other) or not open(other) then continue end
        local dy = row(other) - row(hex)
        local dx = 2 * (column(other) - column(hex)) + row(hex) % 2 - row(other) % 2
        local apart = dx * dx + 3 * dy * dy
        if apart < least then best, least = other, apart end
    end
    return best
end

return table.freeze({
    direction = direction,
    northeast = northeast, east = east, southeast = southeast,
    southwest = southwest, west = west, northwest = northwest,
    columns = columns, rows = rows, cells = cells,
    column = column, row = row, valid = valid,
    neighbor = neighbor, neighbors = neighbors, distance = distance, gap = gap, toward = toward, within = within, nearest = nearest,
})
