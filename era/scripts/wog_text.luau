--!strict
--@library
-- WoG 3. The number of the new name or description of an artifact, from 175000.
-- The first list is for option 102 alone, the second for 71 alone, the third for both.
local api = require("./api")
local say = require("./text_wog_3").say
local profile: {[string]:number?} = api.profile
local names: {{[number]:number}} = {
    {
    },
    {
        [100] = 302,
        [105] = 308,
        [107] = 310,
    },
    {
        [100] = 302,
        [105] = 308,
        [107] = 310,
    },
}
local artifacts: {{[number]:number}} = {
    {
        [56] = 263,
        [57] = 264,
        [58] = 265,
        [59] = 266,
        [92] = 272,
        [93] = 273,
        [100] = 274,
        [101] = 275,
        [102] = 276,
        [103] = 277,
        [104] = 278,
        [105] = 279,
        [107] = 280,
        [126] = 281,
    },
    {
        [7] = 282,
        [13] = 283,
        [19] = 284,
        [25] = 285,
        [54] = 286,
        [55] = 287,
        [56] = 288,
        [76] = 292,
        [77] = 293,
        [78] = 294,
        [79] = 295,
        [80] = 296,
        [81] = 297,
        [82] = 298,
        [92] = 299,
        [93] = 300,
        [100] = 301,
        [101] = 303,
        [102] = 304,
        [103] = 305,
        [104] = 306,
        [105] = 307,
        [107] = 309,
        [139] = 311,
    },
    {
        [7] = 282,
        [13] = 283,
        [19] = 284,
        [25] = 285,
        [54] = 286,
        [55] = 287,
        [56] = 312,
        [57] = 264,
        [58] = 265,
        [59] = 266,
        [76] = 292,
        [77] = 293,
        [78] = 294,
        [79] = 295,
        [80] = 296,
        [81] = 297,
        [82] = 298,
        [92] = 315,
        [93] = 316,
        [100] = 317,
        [101] = 318,
        [102] = 319,
        [103] = 320,
        [104] = 321,
        [105] = 322,
        [107] = 323,
        [126] = 281,
        [139] = 311,
    },
}
local limits={1000,500,250,100}

-- The sentences at the end of a description (lines 912 to 960). ERA Scripts' options 776 and 786
-- write their texts for seven of these artifacts before the script adds them.
local function added(id: number, difficulty: number): string
    if profile.wog_skill_text==nil then return "" end
    local first, second = profile.wog_artifact_boost~=nil, profile.wog_enhanced_artifacts~=nil
    local text = ""
    if first and (id==16 or (id>=63 and id<=67)) then text ..= say("wog.102."..id) end
    if second and id>=66 and id<=68 then text ..= say("wog.71.diplomatic") end
    if first and difficulty>0 then
        local limit=limits[difficulty]
        if id==65 then text ..= say("wog.102.65a",{goldLimit=limit*100})
        elseif id==67 then text ..= say("wog.102.67a",{unitLimit=limit}) end
    end
    return text
end
return {names=names, artifacts=artifacts, added=added}
