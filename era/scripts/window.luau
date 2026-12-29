--!strict
--@library
-- What a script answers to the events of its window: changes of the items, by
-- their numbers in the template, and the message boxes that ERM opens with IF.
local api = require("./api")
type Input = api.Window
type View = api.WindowResult
type Op = "text" | "frame" | "set" | "clear" | "color" | "sprite" | "picture" | "player" | "x" | "y"
    | "width" | "height" | "enable" | "hint" | "hotkey"

local function change(r: View, op: Op, item: number, value: number, text: string)
    local one = r.changes[r.count]
    one.op, one.item, one.value, one.text = op, item, value, text
    r.count += 1
end

local function text(r: View, item: number, value: string | number) change(r, "text", item, 0, tostring(value)) end
local function frame(r: View, item: number, value: number) change(r, "frame", item, value, "") end
local function hint(r: View, item: number, value: string) change(r, "hint", item, 0, value) end
-- The same words on the item and in the line for hints.
local function label(r: View, item: number, value: string)
    text(r, item, value)
    hint(r, item, value)
end
local function color(r: View, item: number, value: number) change(r, "color", item, value, "") end
local function sprite(r: View, item: number, name: string) change(r, "sprite", item, 0, name) end
local function picture(r: View, item: number, name: string) change(r, "picture", item, 0, name) end
local function enable(r: View, item: number, on: boolean) change(r, "enable", item, if on then 1 else 0, "") end
-- One more key of a button, by its scan code.
local function hotkey(r: View, item: number, key: number) change(r, "hotkey", item, key, "") end
-- DL:A item/5/6 and DL:A item/6/6: active and drawn.
local function visible(r: View, item: number, on: boolean) change(r, if on then "set" else "clear", item, 6, "") end
local function move(r: View, item: number, x: number, y: number)
    change(r, "x", item, x, "")
    change(r, "y", item, y, "")
end
local function place(r: View, item: number, x: number, y: number, width: number, height: number)
    move(r, item, x, y)
    change(r, "width", item, width, "")
    change(r, "height", item, height, "")
end

-- The frame takes the color of this player; it is no item of the template.
local function owner(r: View, player: number) change(r, "player", 30000, player, "") end

local function click(r: View) r.sound = "Button.wav" end
local function popup(r: View, words: string) r.box.kind, r.box.text = "popup", words end
local function message(r: View, words: string) r.box.kind, r.box.text = "message", words end
local function question(r: View, words: string) r.box.kind, r.box.text = "question", words end
-- IF:D with one line to fill, the explanation above and the title at the line.
local function line(r: View, words: string, title: string)
    r.box.kind, r.box.text, r.box.title, r.box.cancel = "line", words, title, true
end
-- The game's window of one creature, as long as the button is down.
local function monster(r: View, id: number) r.box.kind, r.box.pictures[0].number = "creature", id end
local function open(r: View, window: "difficulty" | "guards" | "computer" | "mixed" | "henchmen" | "mixture") r.box.kind, r.next = "window", window end

-- VR:V reads the number at the start of a text and gives 0 for anything else.
local function number(words: string): number
    local digits = string.match(words, "^%s*([%+%-]?%d+)")
    return if digits then math.clamp(tonumber(digits) or 0, -2147483647, 2147483647) else 0
end

-- Names of the game, which era_window.cpp puts in.
local function creature(id: number, many: boolean?): string
    return "\v" .. (if many then "C" else "c") .. id .. "\f"
end

local function object(id: number): string return "\vo" .. id .. "\f" end
-- A line of genrltxt.txt.
local function general(id: number): string return "\vg" .. id .. "\f" end

return {text=text,frame=frame,hint=hint,label=label,color=color,sprite=sprite,picture=picture,enable=enable,hotkey=hotkey,
    visible=visible,move=move,place=place,click=click,owner=owner,popup=popup,message=message,question=question,line=line,monster=monster,open=open,
    number=number,creature=creature,object=object,general=general}
