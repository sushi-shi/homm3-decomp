--!strict
--@library
-- Looks up an original text and fills its placeholders. A name or a value
-- the text needs and does not get is an error, never a blank on the screen.
--
--   local say = require("./text_wog_69").say
--   say("wog.109.title", {gold = 2000})        @gold@
--   say(115003, {Z141 = hero, Y4 = price})     %Z141 %Y4
--   say(113030, {stake = 300})                 %$stake$
--
-- Color tags {~Red}...{~} become single bytes that font.cpp draws with. The
-- order below is the order there. {~>file.def:frame} and {~>file.def:group:frame}
-- become a picture in the line, which font.cpp draws as well. After the frame may
-- stand valign=top or bottom, mirror, and block for a picture on lines of its own.
-- {~text align=left}...{~} puts lines to the left, center or right.
--
-- The tables hold the English texts. One with a name comes from the language of the player
-- if that has it, one with a number is always English, as in the original.
local api = require("./api")
local colors: {[string]: number} = {
    red=0, gold=1, limegreen=2, dodgerblue=3, orange=4, o=4, white=5, w=5, cyan=6, aqua=6, a=6, lime=7,
    d6d6d6=8, green=9, goldenrod=10, c9c9c9=11, grey=12, gray=12, violet=13, f20202=14,
    yellow=15, y=15, blue=16, b=16, darkgrey=17, darkgray=17, dffffd=18,
    r=19, g=20, mediumpurple=21, maroon=22, chartreuse=23, purple=24, p=24, lightgreen=25,
}
local function code(index: number): string
    if index < 17 then return string.char(0x0e + index) end
    if index < 19 then return string.char(index - 16) end
    local n = index - 19
    return string.char(3, 7 + n // 4, 7 + n // 2 % 2, 7 + n % 2)
end

local function tags(text: string): string
    if not string.find(text, "{~", 1, true) then return text end
    local open: {boolean} = {}
    local drawn = string.gsub(text, "{~([^{}]*)}", function(tag: string): string
        if tag == "" then
            return if table.remove(open) then "\x1f" else ""
        end
        local picture, places, style = string.match(tag, "^>%s*([%w_]+%.%w+)([%d:]*)%s*(.*)$")
        if picture and places and style then
            local first, second = string.match(places, "^:(%d+):?(%d*)")
            local group = if second and second ~= "" then tonumber(first) or 0 else 0
            local image = api.picture(picture, group, tonumber(if second and second ~= "" then second else first) or 0, style)
            return if string.find(style, "block", 1, true) then "\127" .. image .. "\127" else image
        end
        table.insert(open, true)
        -- An alignment is no color. It holds for the lines that begin before its end.
        local side = string.match(tag, "^text align=(%a+)$")
        if side then
            local place = if side == "left" then 0 elseif side == "center" then 1 elseif side == "right" then 2 else nil
            if place == nil then error("no alignment " .. tag) end
            return string.char(3, 8, 8, 8, 7 + place // 2, 7 + place % 2)
        end
        -- In a wrapped line the widget's own color is explicit.
        if tag == "00000000" then return "\x0b" end
        local index = colors[string.lower(tag)]
        if index == nil then error("no color " .. tag) end
        return code(index)
    end)
    -- A block begins and ends a line. Its edges are the byte 127 until here.
    drawn = string.gsub(drawn, "^\127", "")
    drawn = string.gsub(drawn, "\127$", "")
    drawn = string.gsub(drawn, "\n\127", "\n")
    drawn = string.gsub(drawn, "\127\n", "\n")
    return (string.gsub(drawn, "\127+", "\n"))
end

type Values = {[string]: string | number}
type Say = (key: string | number, values: Values?) -> string

local function bind(texts: {[string]: string}): Say
    return function(key: string | number, values: Values?): string
        local text = texts[tostring(key)]
        if text == nil then error("no text " .. tostring(key)) end
        if type(key) == "string" then text = api.translated(key) or text end
        local function fill(name: string): string
            local value = if values then values[name] else nil
            if value == nil then error("text " .. tostring(key) .. " needs " .. name) end
            return tostring(value)
        end
        -- One pass over both kinds, so a filled value is never read again.
        local out, from = {}, 1
        while true do
            local at = string.find(text, "[@%%]", from)
            if not at then break end
            table.insert(out, string.sub(text, from, at - 1))
            local name = string.match(text, "^@([%w_]+)@", at)
            local code = string.match(text, "^%%([VWXYyZz]%-?%w+)", at)
            local macro = string.match(text, "^%%%$(%w+)%$", at)
            local digits = if code then string.match(code, "^%a%-?%d+") else nil
            if name then
                table.insert(out, fill(name))
                from = at + #name + 2
            elseif macro then
                table.insert(out, fill(macro))
                from = at + #macro + 3
            elseif code then
                -- "%Z23Win" is Z23 followed by a word. "%Vp" names a variable.
                local id = digits or string.sub(code, 1, 2)
                table.insert(out, fill(id))
                from = at + #id + 1
            elseif string.sub(text, at, at + 1) == "%%" then
                table.insert(out, "%")
                from = at + 2
            else
                table.insert(out, string.sub(text, at, at))
                from = at + 1
            end
        end
        table.insert(out, string.sub(text, from))
        return tags(table.concat(out))
    end
end

return table.freeze({bind=bind, tags=tags})
