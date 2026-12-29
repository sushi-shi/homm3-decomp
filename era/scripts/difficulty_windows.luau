--!strict
--@library
-- "new game difficulty.erm", lines 32-1450, 2159-2300 and 5328-5481: the windows
-- 13, 44 and 45 of the Difficulty Mod. diff_set.txt, diff_neu.txt and diff_her.txt
-- hold their items.
--
-- Each child window commits on OK and discards its pending edits on Cancel.
-- The main window passes the final choices to the map and its settings file.
local api = require("./api")
local conf = require("./difficulty_options")
local w = require("./window")
local options = require("./option_values")
local mix = require("./mix_constants")
local say = require("./text_dm_new_game_difficulty").say
local henchmen = require("./text_dm_enhanced_henchmen_config").say
local get, put = bit32.extract, bit32.replace
type E = api.Window
type R = api.WindowResult

local v = options.v
local function write(r: R) options.write(r, "all") end
local function confirm(r: R)
    write(r)
    r.close = "accept"
end
-- -1000 AMER_HumanAI.erm 14-19. Box 55 can be ticked during editing.
-- Human AI clears it after each reload and when the main window closes.
local function equipment(r: R)
    if r.values[v.humanAI] == 1 then r.values[v.ai] = put(r.values[v.ai], 0, 7) end
end
local function restore(r: R)
    options.restore(r, "all")
    equipment(r)
end

local function flag(r: R, word: number, bit: number): boolean return get(r.values[word], bit, 1) == 1 end
local function set(r: R, word: number, bit: number, value: number, width: number?)
    r.values[word] = put(r.values[word], value, bit, width or 1)
end
local function field(r: R, word: number, bit: number, width: number): number return get(r.values[word], bit, width) end

local function now(r: R): api.Challenge
    -- Line 1382: OK without a level closes window 45 before it asks for the days.
    local day = if r.values[v.riseDay] > 0 then r.values[v.riseDay] else conf.noDay
    return {day=1, ai=conf.withRise(r.values[v.ai], if r.values[v.rising] == 1 then day else 0),
        guards=r.values[v.guards], neutrals=r.values[v.neutrals], reward=-1, doubled=false}
end

local function payday(r: R): number return conf.payday(now(r)) end

-- An option of a part that the launcher has switched off cannot act.
local function absent(r: R, module: string): boolean
    if api.profile[module] then return false end
    w.popup(r, "Attention!\n\nThis option belongs to the part \"" .. module
        .. "\" of the Difficulty Mod, which is switched off in the launcher.")
    return true
end

-- ------------------------------------------------------------ window 13, start

local function start(e: E, r: R)
    local item = e.item
    if e.action == "open" then
        local c: api.Challenge = {day=1, ai=r.values[v.ai], guards=r.values[v.guards],
            neutrals=r.values[v.neutrals], reward=-1, doubled=false}
        r.values[v.ai], r.values[v.guards], r.values[v.neutrals] = conf.ai(c), conf.guards(c), conf.apart(c)
        r.values[v.rising], r.values[v.riseDay] = if conf.rising(c) then 1 else 0, conf.rise(c)
        r.values[v.before] = conf.level(now(r))
        -- Nothing in the file yet: the options as Mixed Neutrals brings them.
        if r.values[v.minimum] == 0 then
            local own: {[number]: number} = {[v.mixed]=1, [v.preset]=api.profile.mixed_neutrals or 4,
                [v.minimum]=mix.defaults.minimum, [v.maximum]=mix.defaults.maximum, [v.spread]=mix.defaults.spread, [v.scale]=mix.defaults.mapScale,
                [v.human]=mix.defaults.scale, [v.aggression]=mix.defaults.aggression, [v.byFaction]=1, [v.allied]=1, [v.move]=1,
                [v.low]=mix.defaults.low, [v.high]=mix.defaults.high}
            for i, value in own do r.values[i] = value end
        end
        write(r)
        w.frame(r, 30, r.values[v.hide])
        w.text(r, 31, say("Diff_Mod.Hide_At_Map_Start"))
        w.hint(r, 30, say("Diff_Mod.Hide_At_Map_Start_Hint"))
        w.hint(r, 31, say("Diff_Mod.Hide_At_Map_Start_Hint"))
        w.text(r, 3, say(if api.profile.advanced_classes then "Diff_Mod.Welcome_Message_1" else "Diff_Mod.Welcome_Message_0"))
        w.text(r, 4, say("Diff_Mod.Configure_Neutrals"))
        w.text(r, 5, say("Diff_Mod.Configure_AI"))
        w.hint(r, 1, say("Diff_Mod.neutral_left_hint"))
        w.hint(r, 2, say("Diff_Mod.AI_right_hint"))
        w.hint(r, 30722, say("Diff_Mod.confirm_button_hint"))
    elseif e.action == "right" then
        if item == 1 then w.popup(r, say("Diff_Mod.LeftHint")) end
        if item == 2 then w.popup(r, say("Diff_Mod.RightHint")) end
    elseif e.action == "release" then
        if item == 1 then w.open(r, "guards") end
        if item == 2 then w.open(r, "computer") end
        if item == 30 or item == 31 then
            r.values[v.hide] = 1 - r.values[v.hide]
            w.frame(r, 30, r.values[v.hide])
            write(r)
        end
        if item == 30722 then
            w.click(r)
            equipment(r)
            confirm(r)
            local s = r.values
            s[v.neutrals] = conf.woken(now(r))
            local c = now(r)
            s[v.ai] = c.ai
            if s[v.reward] < 0 then s[v.reward] = conf.reward(c) end
            -- Lines 2256-2283: these three work at once, then switch themselves off.
            s[v.sizes] = if conf.size(c) > 0 then 1 else 0
            s[v.promote] = get(c.guards, 8, 1)
            s[v.redouble] = get(c.guards, 3, 1)
            s[v.nextGuards] = bit32.band(c.guards, bit32.bnot(256 + 8))
            s[v.nextNeutrals] = put(c.neutrals, 1, 21)
            s[v.growing] = if conf.growing(c) then 1 else 0
            -- A level that rose on its day belongs to this map; the file keeps the
            -- chosen one, unless the player chose another.
            s[v.file] = if s[v.file] >= 0 and conf.level(c) == s[v.before]
                then put(c.ai, get(s[v.file], 0, 3), 0, 3) else c.ai
        end
    end
end

-- -------------------------------------------------- window 44, neutral creatures

local G, N, A = v.guards, v.neutrals, v.ai
-- Check boxes by their item.
type Box = {word: number, bit: number, part: string}
local boxes: {[number]: Box} = {
    [10] = {word=G, bit=5, part="difficulty_guards"}, [11] = {word=G, bit=4, part="difficulty_guards"},
    [12] = {word=G, bit=1, part="difficulty_guards"}, [13] = {word=G, bit=0, part="difficulty_guards"},
    [14] = {word=G, bit=3, part="difficulty_guards"}, [15] = {word=G, bit=8, part="difficulty_guards"},
    [16] = {word=G, bit=6, part="difficulty_guards"}, [17] = {word=G, bit=2, part="difficulty_guards"},
    [18] = {word=G, bit=7, part="difficulty_guards"}, [19] = {word=G, bit=12, part="difficulty_guards"},
    [81] = {word=N, bit=3, part="difficulty_neutrals"}, [83] = {word=A, bit=9, part="difficulty_ai"},
    [84] = {word=G, bit=9, part="difficulty_guards"}, [88] = {word=G, bit=11, part="difficulty_guards"},
    [101] = {word=A, bit=4, part="difficulty_ai"}, [102] = {word=N, bit=5, part="difficulty_neutrals"},
    [103] = {word=A, bit=10, part="difficulty_ai"}, [104] = {word=G, bit=10, part="difficulty_guards"},
    [105] = {word=G, bit=26, part="difficulty_guards"},
}
-- The four presets: field, first bit, width, greatest level and first arrow.
type Level = {item: number, bit: number, width: number, top: number, more: number, key: string}
local presets: {[number]: Level} = {
    [47] = {item=22, bit=0, width=3, top=6, more=0, key="Additionals_troops"},
    [49] = {item=23, bit=15, width=3, top=6, more=1, key="Neutral_exp"},
    [51] = {item=24, bit=11, width=4, top=7, more=1, key="Neutral_stats"},
    [53] = {item=25, bit=18, width=3, top=5, more=1, key="Creature_banks"},
}

local function level(r: R, one: Level): number
    return field(r, N, one.bit, one.width) - one.more
end
local function setLevel(r: R, one: Level, value: number)
    set(r, N, one.bit, value + one.more, one.width)
    -- An arrow of the first preset makes the new stack sizes work again.
    if one.item == 22 then set(r, N, 21, 0) end
end
local function showLevel(r: R, one: Level)
    local n = level(r, one)
    w.text(r, one.item, say(
        if one.item == 22 and n == 6 then "Diff_Mod.Stack_Size_Insane_II"
        elseif one.item == 23 and n == 6 then "Diff_Mod.Exp_Ace"
        else "Diff_Mod.Level_" .. n))
end

local buffs, abilities = 15, 18
-- FU:difm_RefreshExtraDifficultyControls and FU:Neutrals_checkboxes.
local function refresh(r: R)
    w.text(r, 108, get(r.values[G], 13, 2) + 1)
    for item, box in boxes do w.frame(r, item, get(r.values[box.word], box.bit, 1)) end
    w.text(r, 95, conf.percent(now(r)) .. "%")
    w.text(r, 98, say("Diff_Mod.Start_Bonus_Level_" .. conf.boost(now(r))))
    w.frame(r, 71, if api.profile.mixed_neutrals then r.values[v.mixed] else 0)
    local b, a = field(r, G, buffs, 3), field(r, G, abilities, 3)
    w.text(r, 59, b)
    w.text(r, 60, a)
    w.frame(r, 20, math.min(1, b))
    w.frame(r, 21, math.min(1, a))
    w.frame(r, 80, 0)
    w.frame(r, 82, if api.profile.enhanced_henchmen then 1 else 0)
    for item = 85, 87 do w.frame(r, item, 0) end
end

-- The picture shows the name of the reward control until rewards are on.
local function rewardHint(r: R, toggled: boolean, arrow: boolean?)
    local active = flag(r, G, 12)
    local words = say("Diff_Mod.Option_14")
    -- Line 5366 saves the new chance even while the label is off.
    if active or arrow then r.values[v.reward] = conf.reward(now(r)) end
    if active then words = say("Diff_Mod.Reward_Chance", {Y1=r.values[v.reward]}) end
    w.hint(r, 5, words)
    if active or toggled then w.text(r, 106, words) end
end

local option = {
    [43]="Level_Easy", [44]="Level_Medium", [45]="Level_Hard", [26]="Option_1", [27]="Option_2", [28]="Option_3",
    [29]="Option_4", [30]="Option_5", [31]="Option_6", [32]="Option_7", [33]="Option_8", [34]="Option_9",
    [35]="Option_10", [36]="Option_11", [37]="Option_12", [38]="Option_13", [39]="Option_14", [40]="Option_15",
    [41]="Option_16", [72]="Option_17", [73]="Option_18", [74]="Option_19", [75]="Option_35", [76]="Option_36",
    [77]="Raid_Boss_Config_Label", [78]="Arena_Config_Label", [79]="Bounty_Hunter_Config_Label",
    [89]="Neutral_No_Buff_Casts_Label", [70]="Option_70",
}
local hints = {
    [88]="Neutral_No_Buff_Casts_Label", [30721]="cancel_button_hint", [30722]="confirm_button_hint_0",
    [1]="Level_Easy", [2]="Level_Medium", [3]="Level_Hard", [104]="AI_Stack_Experience_Hint",
    [101]="AI_Start_Army_Hint", [102]="Scaling_Speed_Hint", [103]="AI_Start_Bonus_Hint",
    [105]="AI_Battle_Experience_Hint", [84]="Bank_Stack_Size_Label",
}
local details = {
    [1]="Neutral_Preset_1", [2]="Neutral_Preset_2", [3]="Neutral_Preset_3", [30722]="Confirm_Neutral_Settings",
    [30721]="Cancel_Neutral_Settings", [27]="Neutral_exp", [23]="Neutral_exp", [30]="Random_Neutral_Hero",
    [31]="Tougher_Karmic_Battles_on", [32]="Low_Level_Growth", [33]="Double_Growth_Rate",
    [34]="Double_Neutral_Stacks", [35]="Neutral_Stack_Uptier1", [36]="Neutral_Stack_Weekly",
    [38]="Battle_Commander_Active", [39]="Battle_Reward_Active", [40]="Anzahl_Buffs", [41]="Anzahl_Abilities",
    [70]="Mixed_Neutrals_Text", [72]="Stack_Exp_Rebalance", [73]="Aggression_Modifier",
    [74]="Enhanced_Henchmen_Config", [75]="Neutral_Commander", [76]="Dif_Neutral_Boost",
    [84]="Bank_Stack_Size_Hint", [88]="Neutral_No_Buff_Casts_Hint", [89]="Neutral_No_Buff_Casts_Hint",
    [93]="Battle_Experience_Hint", [94]="Battle_Experience_Hint", [95]="Battle_Experience_Hint",
    [96]="Battle_Experience_Hint", [97]="Dif_Neutral_Boost", [98]="Dif_Neutral_Boost", [99]="Dif_Neutral_Boost",
    [107]="Growth_Limit_Control_Hint", [108]="Growth_Limit_Control_Hint", [109]="Growth_Limit_Control_Hint",
    [101]="AI_Start_Army_Hint", [102]="Scaling_Speed_Hint", [103]="AI_Start_Bonus_Hint",
    [104]="AI_Stack_Experience_Hint", [105]="AI_Battle_Experience_Hint",
}
local missing = {[80]="Stack_Exp_Missing_Mod", [85]="RaidBoss_Missing_Mod", [86]="Arena_Missing_Mod",
    [87]="Bounty_Missing_Mod"}

-- FU:Neutrals_reset. Battle experience and battle rewards stay the player's choice.
local function clean(r: R)
    for _, bit in {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11} do set(r, G, bit, 0) end
    set(r, G, buffs, 0, 3)
    set(r, G, abilities, 0, 3)
    set(r, N, 3, 0)
    set(r, N, 7, 0, 4)
    set(r, A, 9, 0)
    for i = 1, 3 do w.frame(r, i, 2 * i - 2) end
    for i = 6, 8 do w.frame(r, i, 0) end
end

-- What one draw adds to a preset, by its number.
local function gift(r: R, n: number, hard: boolean, second: boolean)
    if n == 0 then set(r, G, 5, 1)
    elseif n == 1 then set(r, G, 7, 1)
    elseif n == 2 then set(r, G, 4, 1)
    elseif n == 3 then set(r, G, buffs, 1, 3)
    elseif n == 4 then set(r, G, abilities, 1, 3)
    elseif n == 5 then set(r, G, 6, 1)
    elseif n == 6 then set(r, G, 2, 1)
    elseif n == 7 then set(r, G, 1, 1)
    elseif n == 8 then set(r, G, 0, 1)
    end
    if hard then
        if n == 9 then
            if second then set(r, G, buffs, 2, 3) else set(r, G, 8, 1) end
        elseif n == 10 then
            if second then set(r, G, abilities, 2, 3) else set(r, G, 3, 1) end
        elseif n == 11 then set(r, A, 9, 1)
        elseif n == 12 then set(r, N, 7, 2, 4)
        elseif n == 13 then set(r, G, 9, 1)
        elseif n == 14 then set(r, G, 11, 1)
        end
    elseif n == 9 then set(r, A, 9, 1)
    elseif n == 10 then set(r, N, 7, 1, 4)
    elseif n == 11 then set(r, G, 9, 1)
    elseif n == 12 then set(r, G, 11, 1)
    end
end

local function preset(r: R, which: number)
    w.click(r)
    clean(r)
    w.frame(r, which, 2 * which - 1)
    w.frame(r, which + 5, 1)
    w.frame(r, 5, which + 4)
    r.values[v.face] = which + 4
    for _, one in presets do
        setLevel(r, one, which)
        w.text(r, one.item, say("Diff_Mod.Level_" .. which))
    end
    if which == 1 then
        for _ = 1, 2 do
            local n = api.drawApart(0, 15)
            if n < 4 then gift(r, n, false, false) end
        end
    elseif which == 2 then
        for _ = 1, 2 do gift(r, api.drawApart(0, 12), false, false) end
        gift(r, api.drawApart(0, 1), false, false)
    else
        for i = 1, 3 do gift(r, api.drawApart(2, 14), true, i == 2) end
        set(r, G, 5, 1)
        set(r, G, 7, 1)
    end
    refresh(r)
end

local function step(r: R, word: number, bit: number, width: number, by: number, top: number)
    set(r, word, bit, math.clamp(field(r, word, bit, width) + by, 0, top), width)
end

local function toggle(r: R, item: number)
    w.click(r)
    local box = boxes[item]
    if absent(r, box.part) then return end
    set(r, box.word, box.bit, 1 - get(r.values[box.word], box.bit, 1))
    refresh(r)
end

local function guards(e: E, r: R)
    local item = e.item
    if e.action == "open" then
        restore(r)
        w.frame(r, 5, r.values[v.face])
        for at, key in option do w.label(r, at, say("Diff_Mod." .. key)) end
        for at, key in hints do w.hint(r, at, say("Diff_Mod." .. key)) end
        w.text(r, 93, say("Diff_Mod.Battle_Experience_Label"))
        for _, one in presets do showLevel(r, one) end
        refresh(r)
        rewardHint(r, false)
    elseif e.action == "press" then
        if item >= 1 and item <= 3 then
            if not (absent(r, "difficulty_guards") or absent(r, "difficulty_neutrals")) then preset(r, item) end
        elseif item >= 10 and item <= 19 then
            toggle(r, item)
        elseif item == 20 or item == 21 then
            w.click(r)
            if absent(r, "difficulty_guards") then return end
            local bit = if item == 20 then buffs else abilities
            set(r, G, bit, if field(r, G, bit, 3) > 0 then 0 else 1, 3)
            refresh(r)
        elseif item == 71 then
            w.click(r)
            if not api.profile.mixed_neutrals then
                w.popup(r, say("Diff_Mod.Mixed_Neutrals_Missing"))
                return
            end
            r.values[v.mixed] = 1 - r.values[v.mixed]
            w.frame(r, 71, r.values[v.mixed])
            if r.values[v.mixed] == 1 then w.open(r, "mixed") end
        elseif item == 82 then
            -- "enhanced henchmen config.erm", lines 10-22.
            w.click(r)
            if not api.profile.enhanced_henchmen and not api.profile.wog_henchmen then
                w.popup(r, henchmen("Diff_Mod.Hench_Option_Off"))
            elseif not api.profile.enhanced_henchmen then
                w.popup(r, henchmen("Diff_Mod.Hench_Missing_Mod"))
            elseif api.profile.difficulty_henchmen then
                w.open(r, "henchmen")
            else
                absent(r, "difficulty_henchmen")
            end
        end
    elseif e.action == "release" then
        local one = presets[item] or presets[item - 1]
        if one and item >= 47 and item <= 54 then
            if absent(r, "difficulty_neutrals") then return end
            setLevel(r, one, math.clamp(level(r, one) + (if presets[item] then -1 else 1), 0, one.top))
            showLevel(r, one)
        elseif item >= 55 and item <= 58 then
            if absent(r, "difficulty_guards") then return end
            step(r, G, if item < 57 then buffs else abilities, 3, if item % 2 == 1 then -1 else 1, 4)
            refresh(r)
        elseif missing[item] then
            w.click(r)
            w.popup(r, say("Diff_Mod." .. missing[item]))
            refresh(r)
        elseif item == 82 then
            -- Line 459 counts it among its boxes, too.
            w.click(r)
            refresh(r)
        elseif item == 89 then
            toggle(r, 88)
        elseif boxes[item] and item > 21 then
            toggle(r, item)
        elseif item == 94 or item == 96 then
            w.click(r)
            if absent(r, "difficulty_guards") then return end
            set(r, G, 21, math.clamp(conf.percent(now(r)) // 10 + (if item == 94 then -1 else 1), 1, 20), 5)
            refresh(r)
        elseif item == 97 or item == 99 then
            w.click(r)
            if absent(r, "difficulty_neutrals") then return end
            step(r, N, 7, 4, if item == 97 then -1 else 1, 10)
            refresh(r)
        elseif item == 107 or item == 109 then
            w.click(r)
            if absent(r, "difficulty_guards") then return end
            step(r, G, 13, 2, if item == 107 then -1 else 1, 3)
            set(r, G, 2, 1)
            refresh(r)
        elseif item == 30721 then
            restore(r)
            r.close = "cancel"
            return
        elseif item == 30722 then
            confirm(r)
            return
        end
        if (item >= 1 and item <= 3) or (item >= 10 and item <= 21) or (item >= 47 and item <= 58)
            or (item >= 80 and item <= 84) or (item >= 94 and item <= 99) then
            rewardHint(r, item == 19, item == 94 or item == 96 or item == 97 or item == 99)
        elseif flag(r, G, 12) and (item == 107 or item == 109 or (item >= 101 and item <= 105 and item ~= 104)) then
            rewardHint(r, false)
        end
    elseif e.action == "right" then
        if item == 22 or item == 26 then w.popup(r, say("Diff_Mod.Additionals_troops" .. level(r, presets[47])))
        elseif item == 24 or item == 28 then w.popup(r, say("Diff_Mod.Neutral_stats" .. level(r, presets[51])))
        elseif item == 25 or item == 29 then w.popup(r, say("Diff_Mod.Creature_banks" .. level(r, presets[53])))
        elseif item == 37 then
            -- Lines 3915 and FU:difm_InitGrowthLimits.
            local limits: {[string]: string | number} = {}
            for i, count in {40000, 30000, 25000, 20000, 16000, 12000, 10000} do
                limits["level" .. i] = math.clamp(count * (field(r, G, 13, 2) + 1) // 2, 4000, 1000000)
            end
            w.popup(r, say("Diff_Mod.Neutral_Growth_10000", limits))
        elseif details[item] then
            w.popup(r, say("Diff_Mod." .. details[item]))
        end
    elseif e.action == "answer" and (r.values[v.mixed] ~= e.values[v.mixed]) then
        refresh(r)
    end
end

-- --------------------------------------------------- window 45, computer players

local words = {
    [41]="Level_Easy", [44]="Level_Medium", [45]="Level_Hard", [46]="Level_Extreme", [47]="Level_Insane",
    [38]="Level_Choose_0", [11]="quantity_0",
}
local names = {
    [60]="AI_Recover_Losses", [61]="AI_Compensation", [62]="AI_Useful_Spells", [63]="AI_has_no_DD",
    [64]="Progressive_Text_3", [65]="AI_Artifacts_Eq", [66]="AI_Unit_Scaling",
}
local tips = {
    [30721]="cancel_button_hint", [30722]="confirm_button_hint_0", [1]="AI_Level_Easy", [2]="AI_Level_Normal",
    [3]="AI_Level_Hard", [4]="AI_Level_Extreme", [5]="AI_Level_Insane", [11]="Exp_Bonus", [12]="Movement_Bonus",
    [13]="Prim_Bonus", [14]="Points_Bonus", [15]="Gold_Bonus", [16]="Res_Bonus", [17]="Crea_Bonus",
    [18]="Crea_Bonus", [19]="Crea_Bonus", [20]="Crea_Bonus", [21]="Crea_Bonus", [22]="Crea_Bonus", [23]="Crea_Bonus",
}
-- AI Compensation and the starting army box in window 44 describe the
-- same grant. Both change the switch that already controls it on day one.
local ticks: {[number]: Box} = {
    [50] = {word=A, bit=3, part="difficulty_ai"}, [52] = {word=A, bit=5, part="difficulty_ai"},
    [53] = {word=A, bit=6, part="difficulty_ai"}, [55] = {word=A, bit=7, part="difficulty_ai"},
    [51] = boxes[101], [56] = {word=N, bit=6, part="difficulty_neutrals"},
}
local function showTicks(r: R)
    for item, box in ticks do w.frame(r, item, get(r.values[box.word], box.bit, 1)) end
    w.frame(r, 54, r.values[v.rising])
end

-- FU:Configure_AI_Preset, also run for the current level when the window opens.
local function choose(r: R, n: number)
    w.click(r)
    for i = 1, 4 do w.frame(r, i, 2 * i - 2) end
    for i = 6, 10 do w.frame(r, i, 0) end
    if n < 5 then w.frame(r, n, 2 * n - 1) end
    w.frame(r, n + 5, 1)
    w.frame(r, 40, math.min(4, n))
    local gain = conf.gains[n]
    w.text(r, 25, gain.experience)
    w.text(r, 26, gain.movement)
    w.text(r, 27, if tonumber(gain.primary) then gain.primary else say("Diff_Mod." .. gain.primary))
    w.text(r, 28, gain.mana)
    w.text(r, 29, gain.gold)
    w.text(r, 30, gain.common)
    for tier, count in conf.aid[n] do w.text(r, 30 + tier, count) end
    set(r, A, 0, n, 3)
    if n == 5 then
        r.values[v.rising] = 0
        w.frame(r, 54, 0)
    end
end

local function askDay(r: R)
    r.values[v.riseDay] = 100
    w.line(r, say("Diff_Mod.Progressive_Text_1"), say("Diff_Mod.Progressive_Text_2", {day=payday(r)}))
    r.mark = 3
end
local function late(r: R, cancelled: boolean?)
    if r.values[v.riseDay] < payday(r) then
        r.values[v.riseDay] = payday(r)
        if not cancelled then
            w.message(r, say("Diff_Mod.Progressive_Day_Adjusted", {day=payday(r)}))
            r.mark = 5
            return
        end
    end
    confirm(r)
end
local function afterPayday(r: R)
    if r.values[v.rising] == 1 then askDay(r) else confirm(r) end
end

local function computer(e: E, r: R)
    local item = e.item
    if e.action == "answer" then
        -- Cancel leaves the prompt's default in place. A blank OK is invalid.
        local n = w.number(e.line)
        if e.mark == 1 then
            if e.reply < 0 then
                afterPayday(r)
            elseif n >= 1 and n <= 999 then
                r.values[A] = conf.withPayday(r.values[A], n)
                afterPayday(r)
            else
                w.message(r, say("Diff_Mod.Out_Range_1"))
                r.mark = 2
            end
        elseif e.mark == 2 then
            afterPayday(r)
        elseif e.mark == 3 then
            if e.reply < 0 then
                late(r, true)
            elseif n >= 1 and n <= 999 then
                r.values[v.riseDay] = n
                late(r)
            else
                w.message(r, say("Diff_Mod.Out_Range_2"))
                r.mark = 4
            end
        elseif e.mark == 4 then
            late(r)
        elseif e.mark == 5 then
            confirm(r)
        end
    elseif e.action == "open" then
        restore(r)
        for at, key in words do w.text(r, at, say("Diff_Mod." .. key)) end
        for at, key in names do w.label(r, at, say("Diff_Mod." .. key .. "_0")) end
        for at, key in tips do w.hint(r, at, say("Diff_Mod." .. key)) end
        showTicks(r)
        local n = conf.level(now(r))
        if n > 0 then choose(r, n) end
    elseif e.action == "press" then
        if item >= 1 and item <= 5 then
            if not absent(r, "difficulty_ai") and field(r, A, 0, 3) ~= item then choose(r, item) end
        elseif item >= 50 and item <= 56 then
            w.click(r)
            local box = ticks[item]
            if absent(r, if box then box.part else "difficulty_ai") then return end
            if box then set(r, box.word, box.bit, 1 - get(r.values[box.word], box.bit, 1))
            else r.values[v.rising] = 1 - r.values[v.rising] end
            showTicks(r)
        end
    elseif e.action == "right" then
        if item >= 1 and item <= 5 then w.popup(r, say("Diff_Mod.Bonus" .. item)) end
        if names[item] then w.popup(r, say("Diff_Mod." .. names[item])) end
    elseif e.action == "release" then
        if item == 30721 then
            restore(r)
            r.close = "cancel"
        elseif item == 30722 then
            if field(r, A, 0, 3) == 0 then
                confirm(r)
                return
            end
            r.values[A] = conf.withPayday(r.values[A], 15)
            w.line(r, say("Diff_Mod.Payday_Text_1"), say("Diff_Mod.Payday_Text_2"))
            r.mark = 1
        end
    end
end

local owner = if api.profile.difficulty_ai then "difficulty_ai" elseif api.profile.difficulty_guards then
    "difficulty_guards" else "difficulty_neutrals"
-- The first part that is switched on answers for all of them.
local function window(e: E, r: R)
    if e.window == "difficulty" then start(e, r)
    elseif e.window == "guards" then guards(e, r)
    elseif e.window == "computer" then computer(e, r) end
end

local function only<E, R>(answer: (E, R) -> ()): (module: string) -> (E, R, number) -> ()
    return function(module)
        return function(e, r, _) if module == owner then answer(e, r) end end
    end
end

return {window=only(window), screen=only(conf.screen), menu=only(conf.menu), store=only(conf.store)}
