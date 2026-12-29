--!strict
--@library
-- The two windows of Mixed Neutrals: 47, its options in the Difficulty Mod ("new
-- game difficulty.erm", lines 1632-2158), and the popup of "mix - main.erm",
-- lines 200-245, with a picture for each stack.
local api = require("./api")
local w = require("./window")
local options = require("./option_values")
local f = require("./framework")
local say = require("./text_dm_new_game_difficulty").say
type E = api.Window
type R = api.WindowResult
local v = options.v

local labels = {
    [43]="Level_Easy", [47]="Level_Medium", [45]="Level_Hard", [38]="Level_Choose_1", [26]="Option_20",
    [27]="Option_21", [28]="Option_22", [29]="Option_23", [30]="Option_24", [31]="Option_25", [32]="Option_26",
    [33]="Option_27", [34]="Option_28", [35]="Option_29", [36]="Option_30", [37]="Option_31", [41]="Option_32",
    [70]="Option_33", [71]="Option_34",
}
local details = {
    [30721]="Cancel_Mixed_Settings", [30722]="Confirm_Mixed_Settings", [26]="Option_20_Info", [22]="Option_20_Info",
    [27]="Option_21_Info", [23]="Option_21_Info", [28]="Option_22_Info", [24]="Option_22_Info",
    [29]="Option_23_Info", [25]="Option_23_Info", [30]="Option_24_Info", [31]="Option_25_Info",
    [32]="Option_26_Info", [33]="Option_27_Info", [34]="Option_28_Info", [35]="Option_29_Info",
    [36]="Option_30_Info", [37]="Option_31_Info", [41]="Option_32_Info", [70]="Option_33_Info",
    [72]="Option_33_Info", [71]="Option_34_Info", [73]="Option_34_Info", [90]="StackCount.Info",
    [91]="StackCount.Info", [92]="StackCount.Info", [93]="StackCount.Info", [94]="StackCount.Info",
}
for i = 80, 86 do details[i] = "Slot_Example" end

-- FU:difm_RefreshStackCountPreset.
local function battleStacks(r: R)
    local n = r.values[v.preset]
    w.text(r, 90, say("Diff_Mod.StackCount.Label"))
    w.text(r, 91, say("Diff_Mod.StackCount.Preset" .. n))
    w.text(r, 94, say(if n == 0 then "Diff_Mod.StackCount.ClassicNote" else "Diff_Mod.StackCount.ActiveNote"))
end

-- Which of the creatures drawn stands in each of the seven pictures.
local places = {{1,1,1,1,1,1,1}, {1,2,1,2,1,2,1}, {1,1,3,3,3,2,2}, {1,2,3,4,1,2,3}, {1,2,3,4,5,2,1},
    {1,2,3,4,5,6,1}, {1,2,3,4,5,6,7}}

-- FU:Mixed_Neutrals_checkboxes. The third argument draws new creatures.
local function refresh(r: R, pictures: boolean)
    local s = r.values
    for item, value in {[10]=s[v.byFaction], [11]=s[v.allied], [12]=s[v.move], [14]=s[v.relentless], [15]=0,
        [18]=s[v.exact], [16]=1 - s[v.regular], [19]=if s[v.aggression] == 0 then 0 else 1,
        [21]=math.min(1, s[v.spread])} do
        w.frame(r, item, value)
    end
    w.text(r, 59, s[v.aggression])
    w.text(r, 60, s[v.spread])
    if not pictures then return end
    local town = api.drawApart(0, 7) * 14 + 1
    api.drawApart(0, 2)
    local many = s[v.maximum]
    local drawn = {}
    for i = 1, many do
        drawn[i] = if many == 1 or s[v.byFaction] == 0 then api.drawApart(2, 123) else api.drawApart(1, 14) + town
    end
    for i, one in places[many] do w.frame(r, 79 + i, drawn[one]) end
end

local function numbers(r: R)
    local s = r.values
    w.text(r, 22, s[v.minimum])
    w.text(r, 23, s[v.maximum])
    w.text(r, 24, s[v.scale] .. "%")
    w.text(r, 25, s[v.human] .. "%")
    w.text(r, 72, s[v.low])
    w.text(r, 73, "+" .. s[v.high])
end

-- Arrow: value, step, lowest and highest.
local arrows: {[number]: {number}} = {
    [55]={v.aggression,-1,-10,10}, [56]={v.aggression,1,-10,10}, [57]={v.spread,-1,0,5}, [58]={v.spread,1,0,5},
    [74]={v.low,-1,-6,0}, [75]={v.low,1,-6,0}, [76]={v.high,-1,0,6}, [77]={v.high,1,0,6},
}
-- The two scales go in steps of ten from 10 to 460.
local scales: {[number]: {number}} = {[51]={v.scale,-1}, [52]={v.scale,1}, [53]={v.human,-1}, [54]={v.human,1}}
local switches = {[10]=v.byFaction, [30]=v.byFaction, [11]=v.allied, [31]=v.allied, [12]=v.move, [32]=v.move,
    [14]=v.relentless, [33]=v.relentless, [16]=v.regular, [35]=v.regular, [18]=v.exact, [36]=v.exact}

local function release(r: R, item: number)
    local s = r.values
    local arrow, scale = arrows[item], scales[item]
    if arrow then
        s[arrow[1]] = math.clamp(s[arrow[1]] + arrow[2], arrow[3], arrow[4])
        if item < 59 then refresh(r, false) else numbers(r) end
    elseif scale then
        s[scale[1]] = math.clamp(s[scale[1]] // 10 + scale[2], 1, 46) * 10
        numbers(r)
    elseif item >= 47 and item <= 50 then
        -- Fewer and more creatures. The two limits push each other.
        local own, other = if item < 49 then v.minimum else v.maximum, if item < 49 then v.maximum else v.minimum
        local step = if item % 2 == 1 then -1 else 1
        local n = math.clamp(s[own] + step, 1, 7)
        local changed = n ~= s[own]
        if s[own] == s[other] and (item == 48 or item == 49) then s[other] = n end
        s[own] = n
        if changed then refresh(r, true) end
        numbers(r)
    elseif item >= 90 and item <= 93 then
        s[v.preset] = (s[v.preset] + (if item == 92 then 4 else 1)) % 5
        w.click(r)
        battleStacks(r)
    elseif item == 30721 then
        options.restore(r, "mixed")
        r.close = "cancel"
    elseif item == 30722 then
        options.write(r, "mixed")
        r.close = "accept"
    end
end

local function configure(e: E, r: R)
    local s, item = r.values, e.item
    if e.action == "open" then
        battleStacks(r)
        for at, key in labels do w.text(r, at, say("Diff_Mod." .. key)) end
        numbers(r)
        refresh(r, true)
        w.hint(r, 30721, say("Diff_Mod.cancel_button_hint"))
        w.hint(r, 30722, say("Diff_Mod.confirm_button_hint_0"))
        for i = 80, 86 do w.hint(r, i, say("Diff_Mod.Slot_Hint")) end
    elseif e.action == "press" then
        if item < 10 or item > 36 or item == 13 or item == 17 or item >= 22 and item <= 29 then return end
        w.click(r)
        local switch = switches[item]
        if switch then s[switch] = 1 - s[switch] end
        if item == 19 then
            s[v.aggression] = if s[v.aggression] == 0 then 1 else 0
        end
        if item == 21 then s[v.spread] = if s[v.spread] == 0 then 1 else 0 end
        refresh(r, item == 10)
    elseif e.action == "release" then
        release(r, item)
    elseif e.action == "right" and details[item] then
        w.popup(r, say("Diff_Mod." .. details[item]))
    end
end

-- The popup. Values: the creature on the map, seven creatures, their numbers,
-- and whether to show the numbers themselves.
local function mixture(e: E, r: R)
    if e.action ~= "open" then return end
    w.text(r, 20, w.creature(e.values[0], true))
    for i = 0, 6 do
        local unit, count = e.values[1 + i], e.values[8 + i]
        if unit < 0 or count <= 0 then continue end
        w.frame(r, 1 + i, unit + 2)
        w.text(r, 10 + i, if e.values[15] == 1 then "{~DFFFFD}" .. f.formatQuantity(count, 5, 4) .. "{~}"
            else f.fuzzy(count, "short"))
    end
end

local function window(e: E, r: R)
    if e.window == "mixed" then configure(e, r) elseif e.window == "mixture" then mixture(e, r) end
end
return {window=window}
