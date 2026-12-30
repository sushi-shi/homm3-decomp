--!strict
local E = require("../api/events")

type Operation = "text" | "frame" | "clear" | "player" | "enable" | "hint" | "hotkey"

local function change(r: E.WindowResult, op: Operation, item: number, value: number, text: string?)
    local edit = r.changes[r.count]
    edit.item = item
    edit.op = op
    edit.value = value
    edit.text = text or ""
    r.count += 1
end

local function guildLimit(faction: number): number
    if faction == 0 then return 4 end -- Castle
    if faction == 6 or faction == 7 then return 3 end -- Stronghold and Fortress
    return 5
end

return table.freeze({
    change = change, guildLimit = guildLimit,
})
