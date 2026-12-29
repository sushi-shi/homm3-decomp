--!strict
local E = require("../api/events")

local flags = table.freeze({
    upgrades = 1, research = 2, confirmOrders = 4, skipSiege = 8, ally = 16,
    enemy = 32, stats = 64, components = 128, mapLabels = 256,
})
local defaults = 511 - flags.confirmOrders

local function enabled(options: number, flag: number): boolean
    return bit32.btest(if options < 0 then defaults else options, flag)
end

local function pressed(e: E.ScreenCommand, name: string): boolean
    return e.role == "button" and not e.down and e.device == "left" and e.button == name
end

local function imageButton(e: E.ScreenControls, r: E.ScreenControlsResult, name: string, sprite: string,
    words: string, x: number, y: number, width: number, height: number, menu: boolean?)
    if r.count >= e.room or x + width > e.width or y + height > e.height then return end
    local button = r.items[r.count]
    button.name = name
    button.sprite = sprite
    button.hint = words
    button.help = words
    button.x = x
    button.y = y
    button.width = width
    button.height = height
    button.needsTownMenu = menu == true
    button.optional = true
    r.count += 1
end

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
    flags = flags, defaults = defaults, enabled = enabled, pressed = pressed,
    imageButton = imageButton, change = change, guildLimit = guildLimit,
})
