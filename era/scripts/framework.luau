--!strict
--@library
-- ERA framework algorithms independent of the engine. A game ID is a number.
-- Native Luau tables, strings and scoped locals replace the ERM storage APIs.
local api = require("./api")
local function trim(text: string): string
    return (string.gsub(text, "^%s*(.-)%s*$", "%1"))
end

-- era.locale.thousand_separator in WoG/lang/era.json is a space.
local function decorate(value: number): string
    if value >= -1000 and value < 1000 then return tostring(value) end
    local digits = tostring(math.abs(value))
    local first = (#digits - 1) % 3 + 1
    local groups = {string.sub(digits, 1, first)}
    for i = first + 1, #digits, 3 do table.insert(groups, string.sub(digits, i, i+2)) end
    return (if value < 0 then "-" else "") .. table.concat(groups, " ")
end

local suffix = {"K", "M", "G"}
local function formatQuantity(value: number, width: number, digits: number): string
    local sign = if value < 0 then "-" else ""
    if width <= #sign or digits <= 0 then return sign end
    digits = math.min(digits, width - #sign)
    local raw = tostring(value)
    if #raw - #sign <= digits then return raw end
    if digits <= 1 then return tostring(math.clamp(value, -9, 9)) end
    local size = math.min(2147483647, math.abs(value))
    local scale = if size >= 1e9 then 3 elseif size >= 1e6 then 2 else 1
    local base = 1000 ^ scale
    local units = tostring(size // base)
    local room = width - #sign - 1
    if #units > room then return sign .. "0" .. suffix[scale + 1] end
    local count = math.min(digits, room - 1) - #units
    if count > 0 then
        local remainder = string.sub(tostring(size % base + base), 2, count + 1)
        if tonumber(remainder) ~= 0 then units ..= "." .. remainder end
    end
    return sign .. units .. suffix[scale]
end

-- Alg.IntLog2 in era.dll rounds up: 5 gives 3. A mask with one bit gives its index.
local function ceilLog2(value: number): number
    if value < 2 then return 0 end
    return 32 - bit32.countlz(value - 1)
end

local function log2(value: number): number
    if value < 1 then return 0 end
    return 31 - bit32.countlz(value)
end

local limits = {4,9,19,49,99,249,499,999}
-- The monster column of ARRAYTXT.TXT in hmm35wog.pac.
local names = {"A few (1-4)", "Several (5-9)", "A pack (10-19) of", "Lots (20-49) of",
    "A Horde (50-99) of", "A Throng (100-249) of", "A Swarm (250-499) of",
    "Zounds... (500-999)", "A Legion (1000+) of"}
local function fuzzy(count: number, mode: "short" | "range" | "words"): string
    assert(count >= 0, "negative creature count")
    for i, limit in limits do
        if count <= limit then
            local lower = (limits[i - 1] or 0) + 1
            if mode == "words" then return names[i] end
            if mode == "short" and lower >= 100 then return tostring(lower) .. "+" end
            return tostring(lower) .. "-" .. tostring(limit)
        end
    end
    -- (monNum)<2000/(maxTextLength)=(HUMAN_FRIENDLY) joins with AND, so words stop at 2000.
    if count < 2000 and mode == "words" then return names[9] end
    local scale = if count >= 1e6 then 1e6 else 1000
    return tostring(2 ^ log2(count // scale)) .. (if scale == 1000 then "K+" else "M+")
end

local function mask(indices: {number}): number
    local bits = 0
    for _, index in indices do
        assert(index >= 0 and index <= 31, "bit outside word")
        bits = bit32.bor(bits, bit32.lshift(1, index))
    end
    return bits
end

local function indices(bits: number): {number}
    local result = {}
    for i = 0, 31 do
        if bit32.extract(bits, i) == 1 then table.insert(result, i) end
    end
    return result
end

local function pack(values: {number}, widths: {number}): number
    assert(#values == #widths, "field count")
    local word, offset = 0, 0
    for i, width in widths do
        assert(width > 0 and values[i] >= 0 and values[i] < 2 ^ width, "field size")
        word = bit32.replace(word, values[i], offset, width)
        offset += width
    end
    return word
end

local function unpackFields(word: number, widths: {number}): {number}
    local result, offset = {}, 0
    for _, width in widths do
        table.insert(result, bit32.extract(word, offset, width))
        offset += width
    end
    return result
end

-- Keep all intermediate products below 2^53 on the double-precision VM.
local function multiply(a: number, b: number): number
    return (a * (b % 65536) + (a % 65536) * (b - b % 65536)) % 4294967296
end
local function mix(value: number, multiplier: number): number
    local word = value
    for _ = 1, 2 do
        word = multiply(bit32.bxor(word, bit32.rshift(word, 16)), multiplier)
    end
    return bit32.bxor(word, bit32.rshift(word, 16))
end
local function encode(value: number): number return mix(value, 73244475) end
local function decode(value: number): number return mix(value, 295559667) end

local function hash(data: string): number
    local crc = 0xffffffff
    for i = 1, #data do
        crc = bit32.bxor(crc, string.byte(data, i))
        for _ = 1, 8 do
            crc = bit32.bxor(bit32.rshift(crc, 1), if crc % 2 == 1 then 0xedb88320 else 0)
        end
    end
    return bit32.bnot(crc)
end

local function seedFor(parts: {number}): number
    local data = {}
    for _, part in parts do table.insert(data, string.pack("<I4", part % 4294967296)) end
    return hash(table.concat(data))
end

local function split(seed: number): (number, number)
    seed = (seed + 0x9e3779b9) % 4294967296
    local word = multiply(bit32.bxor(seed, bit32.rshift(seed, 15)), 0x85ebca6b)
    word = multiply(bit32.bxor(word, bit32.rshift(word, 13)), 0xc2b2ae35)
    word = bit32.bxor(word, bit32.rshift(word, 16))
    return seed, word
end

-- SplitMix32 in ERA's Extern.pas. Returns the new state followed by a draw
-- from the inclusive range. Nothing depends on the system clock.
local function draw(seed: number, low: number, high: number): (number, number)
    if low >= high then return seed, low end
    local size = high - low + 1
    local limit = (0xffffffff // size) * size
    local word = 0
    for _ = 0, 100 do
        seed, word = split(seed)
        if size == 4294967296 then return seed, if word >= 2147483648 then word - size else word end
        if word < limit then break end
    end
    return seed, low + word % size
end

-- Array_Shuffle (stdlib.erm 934) swaps each item with itself or a later one.
local function shuffle<T>(values: {T})
    for i = 1, #values - 1 do
        local j = api.draw(i - 1, #values - 1) + 1
        values[i], values[j] = values[j], values[i]
    end
end

local function unique<T>(values: {T}, less: (T, T) -> boolean): {T}
    local copy = table.clone(values)
    table.sort(copy, less)
    local result: {T} = {}
    for i, value in copy do
        if i == 1 or value ~= copy[i-1] then table.insert(result, value) end
    end
    return result
end

local function slice<T>(values: {T}, first: number, last: number): {T}
    local result: {T} = {}
    if first < 0 then first += #values + 1 end
    if last < 0 then last += #values + 1 end
    for i = math.max(1, first), math.min(last, #values) do table.insert(result, values[i]) end
    return result
end

-- These helpers operate on dense Luau sequences. Offsets in scenario data
-- are zero-based. A negative count leaves that many entries at the end.
local function span(size: number, offset: number, count: number?): (number, number)
    local start = math.clamp(if offset < 0 then size + offset else offset, 0, size)
    local room = size - start
    local length = count or room
    if length < 0 then length += room end
    return start + 1, math.clamp(length, 0, room)
end

local function section<T>(values: {T}, offset: number, count: number?): {T}
    local start, length = span(#values, offset, count)
    local result: {T} = {}
    table.move(values, start, start + length - 1, 1, result)
    return result
end

local function move<T>(values: {T}, source: number, count: number, dest: number)
    assert(source >= 0 and count >= 0 and dest >= 0, "negative move operand")
    local length = math.min(count, #values - source, #values - dest)
    if length > 0 then table.move(values, source + 1, source + length, dest + 1) end
end

local function splice<T>(values: {T}, offset: number, count: number?, inserts: {T})
    local size = #values
    local start, length = span(size, offset, count)
    local additions = if inserts == values then table.clone(inserts) else inserts
    table.move(values, start + length, size, start + #additions)
    table.move(additions, 1, #additions, start, values)
    for i = size, size - length + #additions + 1, -1 do table.remove(values, i) end
end

local function resize<T>(values: {T}, size: number, fill: T)
    assert(size >= 0, "negative size")
    for i = #values, size + 1, -1 do table.remove(values, i) end
    for i = #values + 1, size do values[i] = fill end
end

local function fill(values: {number}, initial: number, step: number, first: number?, last: number?)
    local value = initial
    for i = math.max(0, first or 0) + 1, math.min(#values, (last or #values) + 1) do
        values[i] = value
        value += step
    end
end

local function reverse<T>(values: {T}, first: number?, last: number?)
    local a, b = math.max(0, first or 0) + 1, math.min(#values, (last or #values) + 1)
    while a < b do
        values[a], values[b] = values[b], values[a]
        a, b = a + 1, b - 1
    end
end

-- Returns the zero-based first match and total. Closures can capture
-- additional arguments or normalize text for a case-insensitive search.
local function matches<T>(values: {T}, test: (T) -> boolean): (number, number)
    local first, total = -1, 0
    for i, value in values do
        if test(value) then
            if first < 0 then first = i - 1 end
            total += 1
        end
    end
    return first, total
end

return table.freeze({trim=trim, decorate=decorate, formatQuantity=formatQuantity, fuzzy=fuzzy,
    log2=log2, ceilLog2=ceilLog2, mask=mask, indices=indices, pack=pack, unpack=unpackFields, encode=encode,
    decode=decode, hash=hash, seedFor=seedFor, split=split, draw=draw, shuffle=shuffle, unique=unique, slice=slice,
    section=section, move=move, splice=splice, resize=resize, fill=fill, reverse=reverse, matches=matches})
