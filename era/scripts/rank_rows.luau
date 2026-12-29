--!strict
--@library
-- The level columns run from 0 to 10. Kind 0 marks a free row.
local api = require("./api")
local spell = require("./ids").spell

local function find(r: api.CreatureRanksResult, kind: string, detail: number): api.MutableRankRow?
    local free: api.MutableRankRow? = nil
    for i = 0,13 do
        local row = r.rows[i]
        if string.char(row.kind) == kind and row.detail == detail then return row end
        if row.kind == 0 and not free then free = row end
    end
    return free
end

local function set(row: api.MutableRankRow, kind: string, detail: number, value: number)
    row.kind = if kind == "" then 0 else string.byte(kind)
    row.detail = detail
    for rank = 0,10 do row.level[rank] = value end
end

-- Advanced Classes 27461-27472 handles elemental summons itself.
-- Option 742 keeps the six ordinary stat rows, in the same order.
local function selectRows(e: api.CreatureRanks, r: api.CreatureRanksResult)
    local kept = 0
    for i = 0,13 do
        local row = r.rows[i]
        local kind = string.char(row.kind)
        if e.classes and string.find("Jacjps", kind, 1, true) and
           row.detail >= spell.fireElemental and row.detail <= spell.airElemental then
            set(row, "", 0, 0)
        elseif e.basic and string.find("ADHmMS", kind, 1, true) then
            if kept ~= i then
                local copy = r.rows[kept]
                copy.kind, copy.detail = row.kind, row.detail
                for rank = 0,10 do copy.level[rank] = row.level[rank] end
            end
            kept += 1
        end
    end
    if e.basic then
        for i = kept,13 do set(r.rows[i], "", 0, 0) end
    end
    -- Enhanced Monsters 386-392 uses the first unoccupied row.
    if e.penetration > 0 or e.slowImmune then
        local row = find(r, "", 0)
        if not row then return end
        if e.penetration > 0 then set(row, "b", string.byte("="), e.penetration)
        else set(row, "w", string.byte("S"), 1) end
    end
end

return {find=find, set=set, selectRows=selectRows}
