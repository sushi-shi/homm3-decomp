--!strict
local E = require("../api/events")
local C = require("../api/catalog")
local Training = require("./troop_training")
local N = require("./battle_numbers")

-- Keep the two halves of the unsigned experience word separate so even
-- the largest army's weighted total survives a split without rounding.
type Pool = {high: number, low: number, count: number}

local function pool(): Pool
    return {high = 0, low = 0, count = 0}
end

local function add(total: Pool, part: E.StackPortion, count: number)
    local xp = Training.points(part.experience)
    total.high += (xp // 65536) * count
    total.low += (xp % 65536) * count
    total.count += count
end

local function xpWord(xp: number): number
    return if xp >= 2147483648 then xp - 4294967296 else xp
end

local function share(total: Pool, size: number, nearest: boolean?): number
    if size <= 0 then return 0 end
    local low = (total.high % size) * 65536 + total.low
    if nearest then low += size // 2 end
    local xp = math.min(4294967295, (total.high // size) * 65536 + low // size)
    return xpWord(xp)
end

-- The first contributing standard sets the mode. Refuse a voluntary
-- merge if it would discard a fifth banner.
local function carry(out: E.StackAward, part: E.StackPortion): boolean
    if part.banners <= 0 then return true end
    if out.banners == 0 then
        out.banner = part.banner
        out.banners = part.banners
        return true
    end
    local count = out.banners + part.banners
    out.banners = math.min(4, count)
    return count <= 4
end

local function split(e: E.StackChange, r: E.StackChangeResult)
    local from = if e.count[0] < e.before[0].count then 0 else 1
    local to = 1 - from
    local donor, resident = e.before[from], e.before[to]
    if e.count[from] > 0 then
        r.after[from].experience = donor.experience
        carry(r.after[from], donor)
    end
    local total = pool()
    add(total, donor, donor.count - e.count[from])
    add(total, resident, resident.count)
    local destination = r.after[to]
    destination.experience = share(total, total.count)
    if e.kind == "combine" then carry(destination, donor) end
    if not carry(destination, resident)
        or (e.kind == "split" and e.count[from] == 0 and not carry(destination, donor)) then
        r.refuse = true
    end
end

local function merge(e: E.StackChange, r: E.StackChangeResult)
    for slot = 0, 6 do
        local total = pool()
        local out = r.after[slot]
        -- Incoming standards lead in a whole-army merge. A bulk purchase
        -- only has resident contributors and dilutes them with recruits.
        for i = 0, e.slots - 1 do
            local j = if e.kind == "merge" then (i + 7) % 14 else i
            if bit32.band(e.sources[slot], bit32.lshift(1, j)) == 0 then continue end
            local part = e.before[j]
            add(total, part, part.count)
            if not carry(out, part) then
                r.refuse = true
                return
            end
        end
        out.experience = share(total, e.count[slot])
    end
end

local function redistribute(e: E.StackChange, r: E.StackChangeResult)
    local retained: {number} = {}
    local available: {number} = {}
    for i = 0, e.slots - 1 do
        local part = e.before[i]
        retained[i + 1] = if e.unit[i] == part.unit then math.min(part.count, e.count[i]) else 0
        available[i + 1] = part.count - retained[i + 1]
    end
    for i = 0, e.slots - 1 do
        if e.count[i] == 0 then continue end
        local total = pool()
        local out = r.after[i]
        if retained[i + 1] > 0 then
            add(total, e.before[i], retained[i + 1])
            carry(out, e.before[i])
        end
        for j = 0, e.slots - 1 do
            if total.count >= e.count[i] then break end
            local part = e.before[j]
            if available[j + 1] == 0 or part.unit ~= e.unit[i] then continue end
            local moved = math.min(available[j + 1], e.count[i] - total.count)
            add(total, part, moved)
            available[j + 1] -= moved
            if retained[j + 1] == 0 and available[j + 1] == 0 then carry(out, part) end
        end
        -- A computer trade can include a purchase. Only existing troops
        -- contribute points, but the recruits share them too.
        local trade = e.kind == "trade" and total.count == e.count[i]
        out.experience = share(total, e.count[i], trade)
    end
end

-- When a saved stack changes type, distinguish a real upgrade from
-- a transformation and from a reused slot. A Sylvan Centaur made from
-- elves or centaurs keeps its equipment but starts without experience.
local function transfer(e: E.StackChange, r: E.StackChangeResult, i: number)
    local part, unit, size = e.before[i], e.unit[i], e.count[i]
    local same = unit == part.unit
    if part.count == 0 or size == 0 or (e.kind == "recruit" and not same) then return end
    local out = r.after[i]
    if e.kind == "arrival" then
        if same then carry(out, part) end
        local total = pool()
        add(total, part, part.count)
        out.experience = share(total, size, true)
        return
    end

    local upgrade = e.kind == "upgrade"
    local changed = e.kind == "reform" and not same
    local reconcile = e.kind == "restore" or e.kind == "sync"
    if reconcile and not same then
        local c = C.creature
        changed = e.kind == "restore" and (unit == c.werewolf or
            (unit == c.sylvanCentaur and (part.unit == c.centaurCaptain or part.unit == c.grandElf)))
        if not changed and not e.upgraded then return end
        upgrade = not changed
    end
    carry(out, part)
    if changed and unit ~= C.creature.werewolf then return end
    local xp = Training.points(part.experience)
    -- Round the upgrade first. An enlarged stack shares the remaining
    -- total with recruits, rounding down a second time.
    if upgrade then xp = xp * 3 // 4 end
    if size > part.count and (reconcile or e.kind == "recruit" or e.kind == "reform") then
        xp = N.divideProduct(part.count, xp, size, 0)
    end
    out.experience = xpWord(xp)
end

local function move(e: E.StackChange, r: E.StackChangeResult)
    if not Training.handles() then return end
    for i = 0, #r.after - 1 do
        local out = r.after[i]
        out.experience = 0
        out.banner = -1
        out.banners = 0
    end
    r.refuse = false
    if e.kind == "split" or e.kind == "combine" then
        split(e, r)
    elseif e.kind == "merge" or e.kind == "purchase" then
        merge(e, r)
    elseif e.kind == "trade" or e.kind == "camp" then
        redistribute(e, r)
    else
        for i = 0, e.slots - 1 do transfer(e, r, i) end
    end
end

return table.freeze({move = move})
