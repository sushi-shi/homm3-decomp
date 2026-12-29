--!strict
local E = require("./events")

-- Declare a layout once per feature and owner. Keep its fields in declaration
-- order across all handlers that share this owner's memory. A fresh owner has
-- zero counters and false flags. Only accepted drafts update the save.
export type Field<T> = {
    read get: ({number}) -> T,
    read set: ({E.MemoryEdit}, T) -> (),
}

local function record()
    local nextSlot = 0

    local function counter(): Field<number>
        local slot = nextSlot
        assert(slot < 16, "a saved record has at most sixteen fields")
        nextSlot += 1
        return table.freeze({
            get = function(cells: {number}): number
                return cells[slot]
            end,
            set = function(edits: {E.MemoryEdit}, value: number)
                local edit = edits[slot]
                edit.value = value
                edit.write = true
            end,
        })
    end

    local function flag(): Field<boolean>
        local value = counter()
        return table.freeze({
            get = function(cells: {number}): boolean
                return value.get(cells) ~= 0
            end,
            set = function(edits: {E.MemoryEdit}, on: boolean)
                value.set(edits, if on then 1 else 0)
            end,
        })
    end

    return table.freeze({counter = counter, flag = flag})
end

return table.freeze({record = record})
