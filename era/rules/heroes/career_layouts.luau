--!strict
-- Windows that Advanced Classes lays out in tables. Their items are known by
-- the numbers in the file, and a missing one is passed over.
local W = require("../api/world")

local function text(window: W.Window, number: number, words: string)
    local item = window:part(number)
    if item then item.text = words end
end

local function hint(window: W.Window, number: number, words: string)
    local item = window:part(number)
    if item then item.hint = words end
end

local function visible(window: W.Window, number: number, on: boolean)
    local item = window:part(number)
    if item then item.visible = on end
end

local function frame(window: W.Window, number: number, index: number)
    local item = window:part(number)
    if item then item.frame = index end
end

local function picture(window: W.Window, number: number, file: string)
    local item = window:part(number)
    if item then item.picture = file end
end

-- Let a picture or a text answer both buttons of the mouse.
local function open(window: W.Window, numbers: {number})
    for _, number in ipairs(numbers) do
        local item = window:part(number)
        if item then item.clickable, item.inspectable = true, true end
    end
end

-- Wait for a click on one of these items: its number, -1 for any other and
-- nothing when the player leaves. The second result tells of the right button.
local function click(window: W.Window, numbers: {number}): (number?, boolean)
    local clicked = window:wait()
    if not clicked then return nil, false end
    for _, number in ipairs(numbers) do
        if window:part(number) == clicked then return number, window.right end
    end
    return -1, false
end

-- A window of texts beside the mouse, or one message if the file is missing.
local function popup(file: string, id: number, first: number, texts: {string})
    local window = W.ui:layout(file, id, false)
    if window then
        for i, words in ipairs(texts) do text(window, first + i - 1, words) end
        -- The texts of the table are fillers.
        local rest = first + #texts
        while window:part(rest) do
            text(window, rest, "")
            rest += 1
        end
        window:peek()
        window:close()
        return
    end
    local rows: {string} = {}
    for _, words in ipairs(texts) do
        if words ~= "" then table.insert(rows, words) end
    end
    W.ui:popup(table.concat(rows, "\n\n"))
end

return table.freeze({
    text = text, hint = hint, visible = visible, frame = frame, picture = picture, open = open, click = click, popup = popup,
})
