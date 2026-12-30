--!strict
-- Windows that Advanced Classes lays out in tables. Their items are known by
-- the numbers in the file, and a missing one is passed over.
local C = require("../api/catalog")
local W = require("../api/world")

-- The windows by the numbers that they have in their files.
export type Dialog = number
local dialog = table.freeze({
    workshop = 50, level = 78, training = 88, bonuses = 89, goblins = 122, passives = 181, bonusHelp = 182,
    promotion = 266, points = 270, options = 271, firstClass = 274, officerClass = 275, officerPromotion = 276,
    officerSpells = 278, artifactSets = 570, class = 667,
})

-- What all of the windows have, and a click on anything that nobody asked for.
export type Button = number
local button = table.freeze({elsewhere = -1, close = 30720, cancel = 30721, okay = 30722})

-- The frames of a box beside a choice.
export type Box = number
local box = table.freeze({empty = 0, marked = 1})

local function text(window: W.Window, number: C.Control, words: string)
    local item = window:part(number)
    if item then item.text = words end
end

local function hint(window: W.Window, number: C.Control, words: string)
    local item = window:part(number)
    if item then item.hint = words end
end

local function visible(window: W.Window, number: C.Control, on: boolean)
    local item = window:part(number)
    if item then item.visible = on end
end

local function frame(window: W.Window, number: C.Control, index: C.Frame)
    local item = window:part(number)
    if item then item.frame = index end
end

local function picture(window: W.Window, number: C.Control, file: string)
    local item = window:part(number)
    if item then item.picture = file end
end

-- Let a picture or a text answer both buttons of the mouse.
local function open(window: W.Window, numbers: {C.Control})
    for _, number in ipairs(numbers) do
        local item = window:part(number)
        if item then item.clickable, item.inspectable = true, true end
    end
end

-- Wait for a click on one of these items: its number, or that of `elsewhere`,
-- and nothing when the player leaves. The second result tells of the right button.
local function click(window: W.Window, numbers: {C.Control}): (C.Control?, boolean)
    local clicked = window:wait()
    if not clicked then return nil, false end
    for _, number in ipairs(numbers) do
        if window:part(number) == clicked then return number, window.right end
    end
    return button.elsewhere, false
end

-- A window of texts beside the mouse, or one message if the file is missing.
local function popup(file: string, id: Dialog, first: C.Control, texts: {string})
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
    dialog = dialog, button = button, box = box,
    text = text, hint = hint, visible = visible, frame = frame, picture = picture, open = open, click = click, popup = popup,
})
