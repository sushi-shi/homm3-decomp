--!strict
--@library
-- Small operations on the current listener's proposal. Nothing here writes
-- game state directly. The host checks and applies the complete response.
local api = require("./api")

local limit = 2147483647

-- Call after the date and player checks. The host resumes this handler
-- with one fresh hero view at a time, in ID order including garrisons.
local function heroes(e: api.Turn, r: api.TurnResult): boolean
    if e.subject == "summary" and e.player >= 0 then
        r.walk = "heroes"
    end
    return e.subject == "hero"
end

-- Add one kind to the requested walk. Consecutive selections with
-- together=true share a pass in map order, regardless of their kind.
local function objects(r: api.TurnResult, kind: number, subtype: number?, exposedOnly: boolean?, together: boolean?)
    local i = r.objects.count
    assert(i < 16, "a walk accepts at most sixteen object selections")
    local row = r.objects.rows[i]
    r.walk = "objects"
    row.kind, row.subtype = kind, subtype or -1
    row.exposedOnly, row.together = exposedOnly == true, together == true
    r.objects.count = i+1
end

-- Return the number of recruits that fit, including earlier edits to
-- this same slot by the caller. Empty slots cannot receive a count.
local function grow(stack: api.TroopSlot, edit: api.TroopChange, wanted: number): number
    if stack.unit < 0 or stack.count <= 0 or wanted <= 0 then return 0 end
    local accepted = math.min(math.floor(wanted), limit - stack.count - edit.count)
    if accepted <= 0 then return 0 end
    edit.count += accepted
    return accepted
end

-- The balance and the edit must each fit a signed 32-bit field.
local function room(wallet: api.Wallet, payment: api.ResourceDelta, resource: number): number
    if wallet.player < 0 then return 0 end
    return math.max(0, math.min(limit, limit - wallet.resources[resource]) - payment.change[resource])
end

local function pay(wallet: api.Wallet, payment: api.ResourceDelta, resource: number, price: number): boolean
    if wallet.player < 0 or price < 0 or price % 1 ~= 0 then return false end
    local delta = payment.change[resource] - price
    if price > 0 and wallet.resources[resource] + delta < 0 then return false end
    payment.change[resource] = delta
    return true
end

local function remember(cell: api.MemoryEdit, value: number)
    cell.write = true
    cell.value = value
end

-- Refuse the entire handoff if even one positive balance would overflow.
-- A negative balance belongs to the original owner.
local function giveStock(e: api.Turn, r: api.TurnResult, to: number)
    local room = e.players[to].capacity
    for resource = 0, 7 do
        if e.wallet.resources[resource] > room[resource] then return end
    end
    r.transfer.enabled = true
    r.transfer.to = to
    for resource = 0, 7 do
        r.transfer.amount[resource] = math.max(0, e.wallet.resources[resource])
    end
end

return table.freeze({
    heroes = heroes, objects = objects, grow = grow, room = room, pay = pay, remember = remember, giveStock = giveStock,
})
