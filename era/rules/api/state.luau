--!strict
local E = require("./events")

-- Declare a layout once per feature and owner. Use the same declaration
-- order in every callback sharing this owner's state. A fresh owner has
-- zero counters and false flags. Only accepted drafts update the save.
export type Field<T, Draft> = {
    read slot: number,
    read get: ({number}) -> T,
    read set: (Draft, T) -> (),
}

local function layout<Draft>(capacity: number, store: (Draft, number, number) -> ())
    local nextSlot = 0

    local function counter(): Field<number, Draft>
        local slot = nextSlot
        assert(slot < capacity, "too many saved fields for this owner")
        nextSlot += 1
        return table.freeze({
            slot = slot,
            get = function(cells: {number}): number
                return cells[slot]
            end,
            set = function(edits: Draft, value: number)
                store(edits, slot, value)
            end,
        })
    end

    local function flag(): Field<boolean, Draft>
        local value = counter()
        return table.freeze({
            slot = value.slot,
            get = function(cells: {number}): boolean
                return value.get(cells) ~= 0
            end,
            set = function(edits: Draft, on: boolean)
                value.set(edits, if on then 1 else 0)
            end,
        })
    end

    local function counters(count: number): {Field<number, Draft>}
        assert(count > 0 and count % 1 == 0, "counter count must be a positive integer")
        local fields: {Field<number, Draft>} = {}
        for i = 0, count - 1 do fields[i] = counter() end
        return table.freeze(fields)
    end

    return table.freeze({counter = counter, counters = counters, flag = flag})
end

local function record()
    return layout(16, function(edits: {E.MemoryEdit}, slot: number, value: number)
        local edit = edits[slot]
        edit.value = value
        edit.write = true
    end)
end

-- Sites and personal visit records already carry the last accepted values.
local function slots(capacity: number)
    return layout(capacity, function(draft: {number}, slot: number, value: number)
        draft[slot] = value
    end)
end

return table.freeze({
    record = record,
    slots = function() return slots(8) end,
    memo = function() return slots(4) end,
})
