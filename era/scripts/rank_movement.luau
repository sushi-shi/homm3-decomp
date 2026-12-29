--!strict
--@library
-- XP is stored per creature. Only a whole departing stack brings its
-- standard. A split in the opposite direction uses the same calculation.
local api = require("./api")
local creature = require("./ids").creature

-- Split a 32-bit share into two 16-bit digits before multiplying by a
-- troop count. The sums and each division are exact in Luau even when
-- the undivided total would exceed the 53-bit significand.
local radix = 65536
type Total = {high: number, low: number, used: number}

local function total(): Total
    return {high=0, low=0, used=0}
end

local function addPoints(t: Total, points: number, count: number)
    if points < 0 then points += 4294967296 end
    t.high += (points // radix) * count
    t.low += (points % radix) * count
    t.used += count
end

local function add(t: Total, source: api.StackPortion, count: number)
    addPoints(t, source.experience, count)
end

local function average(t: Total, size: number, nearest: boolean): number
    if size <= 0 then return 0 end
    local whole = t.high // size
    if whole >= radix then return -1 end
    local rest = (t.high % size) * radix + t.low + (if nearest then size // 2 else 0)
    local points = math.min(4294967295, whole * radix + rest // size)
    return if points > 2147483647 then points-4294967296 else points
end

local function carry(out: api.StackAward, from: api.StackPortion, voluntary: boolean): boolean
    if from.banners == 0 then return true end
    if out.banners == 0 then
        out.banner, out.banners = from.banner, from.banners
        return true
    end
    if voluntary and out.banners + from.banners > 4 then return false end
    out.banners = math.min(4, out.banners + from.banners)
    return true
end

local function split(e: api.StackChange, r: api.StackChangeResult)
    local donor = if e.count[0] < e.before[0].count then 0 else 1
    local recipient = 1-donor
    local a, b = e.before[donor], e.before[recipient]
    local left, joined = r.after[donor], r.after[recipient]
    local moved = a.count-e.count[donor]
    if e.count[donor] > 0 then
        left.experience = a.experience
        carry(left, a, false)
    end
    local xp = total()
    add(xp, a, moved)
    add(xp, b, b.count)
    joined.experience = average(xp, xp.used, false)
    if e.kind == "combine" then
        r.refuse = not (carry(joined, a, true) and carry(joined, b, true))
    else
        carry(joined, b, false)
        if e.count[donor] == 0 then r.refuse = not carry(joined, a, true) end
    end
end

-- Merge a full army only after native placement succeeds. The source
-- mask records each original contribution, including collapsed pairs.
local function merge(e: api.StackChange, r: api.StackChangeResult)
    for slot = 0, 6 do
        local xp, out = total(), r.after[slot]
        for offset = 7, 20 do
            local index = offset % 14
            local part = e.before[index]
            if part.count > 0 and bit32.btest(e.sources[slot], bit32.lshift(1, index)) then
                add(xp, part, part.count)
                if not carry(out, part, true) then
                    r.refuse = true
                    return
                end
            end
        end
        out.experience = average(xp, xp.used, false)
    end
end

-- A town's bulk order folds duplicates into the lowest slot in sequence,
-- then dilutes the resulting experience among the new recruits.
local function purchase(e: api.StackChange, r: api.StackChangeResult)
    for slot = 0, 6 do
        local out, used = r.after[slot], 0
        for source = 0, 6 do
            local part = e.before[source]
            if part.count == 0 or not bit32.btest(e.sources[slot], bit32.lshift(1, source)) then continue end
            local xp = total()
            addPoints(xp, out.experience, used)
            add(xp, part, part.count)
            used = xp.used
            out.experience = average(xp, used, false)
            if not carry(out, part, true) then
                r.refuse = true
                return
            end
        end
        if used > 0 and used < e.count[slot] then
            local xp = total()
            addPoints(xp, out.experience, used)
            out.experience = average(xp, e.count[slot], false)
        end
    end
end

-- The computer reserves veterans in their own slots first. Transfer the
-- remaining creatures in army order. Fresh recruits take the rounded
-- veteran average. A partial donor keeps its own banner.
local function trade(e: api.StackChange, r: api.StackChangeResult)
    local available: {number} = {}
    local retained: {number} = {}
    for i = 0, e.slots-1 do
        local s = e.before[i]
        retained[i] = if s.unit == e.unit[i] then math.min(s.count, e.count[i]) else 0
        available[i] = s.count - retained[i]
    end
    for i = 0, e.slots-1 do
        if e.count[i] == 0 then continue end
        local xp, out = total(), r.after[i]
        if retained[i] > 0 then
            add(xp, e.before[i], retained[i])
            carry(out, e.before[i], false)
        end
        for donor = 0, e.slots-1 do
            if xp.used == e.count[i] then break end
            local part = e.before[donor]
            if available[donor] <= 0 or part.unit ~= e.unit[i] then continue end
            local n = math.min(available[donor], e.count[i]-xp.used)
            add(xp, part, n)
            available[donor] -= n
            if available[donor] == 0 and retained[donor] == 0 then carry(out, part, false) end
        end
        out.experience = if e.kind == "camp" then average(xp, e.count[i], false)
            else average(xp, xp.used, true)
    end
end

local function change(e: api.StackChange, r: api.StackChangeResult)
    r.refuse = false
    for i = 0, e.slots-1 do
        local out = r.after[i]
        out.experience, out.banner, out.banners = 0, -1, 0
    end
    if e.kind == "split" or e.kind == "combine" then split(e,r)
    elseif e.kind == "merge" then merge(e,r)
    elseif e.kind == "trade" or e.kind == "camp" then trade(e,r)
    elseif e.kind == "purchase" then purchase(e,r)
    else
        for i = 0, e.slots-1 do
            local s, out, size = e.before[i], r.after[i], e.count[i]
            if s.count == 0 or size == 0 or (e.kind == "recruit" and e.unit[i] ~= s.unit) then continue end
            local xp = total()
            if e.kind == "reform" and e.unit[i] ~= s.unit and e.unit[i] ~= creature.werewolf then
                carry(out, s, false)
            elseif e.kind == "arrival" then
                add(xp, s, s.count)
                out.experience = average(xp, size, true)
            else
                carry(out, s, false)
                if e.kind == "upgrade" then
                    add(xp, s, 3)
                    out.experience = average(xp, 4, false)
                elseif e.kind == "recruit" or e.kind == "reform" then
                    add(xp, s, math.min(size,s.count))
                    out.experience = average(xp, size, false)
                else
                    out.experience = s.experience
                end
            end
        end
    end
end

return {change=change}
