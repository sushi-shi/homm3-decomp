--!strict
--@option always
-- Window 168, "enhanced henchmen config.erm": the options of Enhanced Henchmen in
-- the Difficulty Mod.
local api = require("./api")
local w = require("./window")
local f = require("./framework")
local options = require("./option_values")
local say = require("./text_dm_enhanced_henchmen_config").say
local v = options.v

-- The options in the order of the items 70 to 75, with their limits.
local fields = {[0]=v.static, v.random, v.percent, v.level, v.daily, v.computer}
local limits = {[0]=1000, 1000, 100, 1000, 1000, 1000}
local people = {[82]=131, [83]=170, [84]=153}
local info = {[10]=6, [11]=7, [12]=8, [30]=6, [31]=7, [32]=8}
for i = 0, 5 do
    info[50 + i] = i
    info[70 + i] = i
end

local function refresh(r: api.WindowResult)
    for i, at in fields do
        w.text(r, 70 + i, f.decorate(r.values[at]) .. (if i == 2 or i == 5 then "%" else ""))
    end
    for i, at in {v.ranks, v.free, v.revive} do w.frame(r, 9 + i, r.values[at]) end
end

local function toggle(r: api.WindowResult, item: number)
    local s = r.values
    w.click(r)
    if item == 10 then
        s[v.ranks] = 1 - s[v.ranks]
        if s[v.ranks] == 0 then s[v.free] = 0 end
    elseif item == 11 then
        s[v.free] = if s[v.free] == 1 then 0 else s[v.ranks]
    else
        s[v.revive] = 1 - s[v.revive]
    end
    refresh(r)
end

local function window(e: api.Window, r: api.WindowResult)
    if e.window ~= "henchmen" then return end
    local item = e.item
    if e.action == "open" then
        w.text(r, 13, say("Diff_Mod.Hench_Dlg_Title"))
        for i = 0, 8 do
            local name = say("Diff_Mod.Hench_Option_" .. i)
            if i < 6 then
                w.text(r, 50 + i, name)
                w.hint(r, 70 + i, name)
            else
                w.label(r, 24 + i, name)
                w.hint(r, 4 + i, name)
            end
        end
        w.hint(r, 30722, say("Diff_Mod.confirm_button_hint_0"))
        w.hint(r, 30721, say("Diff_Mod.cancel_button_hint"))
        for i = 1, 3 do w.hint(r, 81 + i, say("Diff_Mod.Hench_Dlg_Hint" .. i)) end
        refresh(r)
        -- The other four pictures show creatures of other mods, beyond number 196.
        for i = 80, 86 do w.frame(r, i, if people[i] then people[i] + 2 else 0) end
    elseif e.action == "press" then
        local field = fields[item - 70]
        if field then
            local key = "Diff_Mod.Hench_Option_" .. (item - 70)
            w.line(r, say(key .. "_Title", {exp=r.values[field]}), say(key .. "_Legend"))
            r.mark = item
        elseif item >= 10 and item <= 12 then
            toggle(r, item)
        end
    elseif e.action == "answer" then
        local i = e.mark - 70
        if e.line ~= "" and fields[i] then
            r.values[fields[i]] = math.clamp(w.number(e.line), 0, limits[i])
        end
        refresh(r)
    elseif e.action == "right" then
        if info[item] then
            w.popup(r, say("Diff_Mod.Hench_Option_" .. info[item] .. "_Info"))
        elseif people[item] then
            w.monster(r, people[item])
        end
    elseif e.action == "release" then
        if item == 30721 then
            options.restore(r, "henchmen")
            r.close = "cancel"
        elseif item == 30722 then
            options.write(r, "henchmen")
            r.close = "accept"
        end
    end
end
return {onWindow=window}
