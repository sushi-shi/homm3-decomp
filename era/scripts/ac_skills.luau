--!strict
--@library
-- Names and descriptions of the secondary skills. Ranks go from 1 to 5.
local say = require("./text_ac_advanced_classes_skills").say

local function name(skill: number): string
    return say(199100+skill)
end

local function about(skill: number, rank: number): string
    if rank<4 then return say(189499+3*skill+rank) end
    -- The two numbers after 189780 belong to no skill.
    return say(189697+3*skill+rank+(if skill==27 then 2 else 0))
end

return {name=name, about=about}
