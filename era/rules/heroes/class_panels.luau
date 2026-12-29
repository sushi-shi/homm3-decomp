--!strict
local E = require("../api/events")

type Operation = "text" | "frame" | "set" | "clear" | "sprite" | "picture" | "x" | "y" | "width" | "height" | "hint"

local function change(v: E.WindowResult, item: number, op: Operation, value: number, text: string?)
    if v.count >= #v.changes then return end
    local entry = v.changes[v.count]
    v.count += 1
    entry.item = item
    entry.op = op
    entry.value = value
    entry.text = text or ""
end

local function write(v: E.WindowResult, item: number, text: string)
    change(v, item, "text", 0, text)
end

local function frame(v: E.WindowResult, item: number, value: number)
    change(v, item, "frame", value, "")
end

local function visible(v: E.WindowResult, item: number, show: boolean)
    change(v, item, if show then "set" else "clear", 6, "")
end

local function icon(v: E.WindowResult, item: number, file: string, index: number)
    change(v, item, "sprite", 0, file)
    frame(v, item, index)
end

local function box(v: E.WindowResult, message: string, kind: ("message" | "popup")?)
    v.box.kind = kind or "popup"
    v.box.text = message
end

return table.freeze({
    change = change, write = write, frame = frame, visible = visible, icon = icon, box = box,
})
