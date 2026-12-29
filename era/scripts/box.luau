--!strict
--@library
-- The windows ERM opens with IF, for events whose answer carries a "box".
-- Rows and pictures count from 0 in the answer. A row without a text is not
-- drawn and keeps its number.
local api = require("./api")
type Box = api.Box

-- IF:G1, one round button for each row. "start" is the row marked at first.
local function radio(b: Box, title: string, rows: {string}, start: number)
    b.kind, b.text, b.start, b.count = "radio", title, start, #rows
    for i, row in rows do b.rows[i-1] = row end
end

-- IF:G0, a check box for each row. "marked" are the rows marked at first.
local function check(b: Box, title: string, rows: {string}, marked: {[number]: boolean})
    b.kind, b.text, b.count = "check", title, #rows
    for i, row in rows do b.rows[i-1], b.marks[i-1] = row, marked[i-1] == true end
end

-- IF:N with pictures of the kinds that BoxItem names.
local function picture(b: Box, place: number, kind: number, number: number)
    b.pictures[place].kind, b.pictures[place].number = kind, number
end

-- One of the pictures, with a Cancel button.
local function pick(b: Box, words: string) b.kind, b.text, b.wide = "chooseOrCancel", words, true end

-- IF:D with one to four pictures under the text, each with a hint for the line
-- below. With a "question" under the pictures there is a Cancel button.
local function images(b: Box, words: string, files: {string}, hints: {string}, question: string?)
    b.kind, b.text = "line", words
    if question then b.caption, b.cancel = question, true end
    for i, file in files do b.images[i-1], b.hints[i-1] = file, hints[i] end
end

-- Monster pictures use a signed word pair, quantity high and species low.
local function troops(count: number, unit: number): number
    local n = (count*65536+unit)%4294967296
    return if n >= 2147483648 then n-4294967296 else n
end

return {troops=troops, radio=radio, check=check, picture=picture, pick=pick, images=images}
