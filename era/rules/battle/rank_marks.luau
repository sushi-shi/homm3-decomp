--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")
local Ranks = require("./stack_ranks")
local Training = require("./troop_training")
local ui = W.ui

-- The marks of ranks and banners, letters that WoG added to the fonts:
--
--     0x13 + n   n chevrons, for a rank from 1 to 4
--     0x18       a sword, for five ranks
--     0x19 + n   n + 1 banners
type Glyph = number
local glyph = table.freeze({chevrons = 0x13, sword = 0x18, banner = 0x19})

local function letter(font: string, number: Glyph): string
    return ui:glyph(font, number) or ""
end

-- Braces make a mark golden.
local function bannerMark(font: string, banners: C.Amount): string
    if banners < 1 then return "" end
    local mark = letter(font, glyph.banner + math.min(3, banners - 1))
    return if banners == 1 then mark else "{" .. mark .. "}"
end

local function rankMark(font: string, rank: Training.Grade): string
    local one = letter(font, glyph.sword)
    if rank >= Training.grade.ace then return "{" .. one .. one .. "}" end
    local line = if rank >= Training.grade.veteran then "{" .. one .. "}" else ""
    local rest = rank % 5
    return if rest > 0 then line .. letter(font, glyph.chevrons + rest) else line
end

-- The line above the number of a stack.
local function count(e: E.CountShown, r: E.CountShownResult)
    local font, rank: Training.Grade, banners = "Verd10B.fnt", Training.grade.basic, 0
    local stack, troop = e.stack, e.troop
    if stack then
        local f = Ranks.of(stack)
        if f.rank < Training.grade.basic then return end
        rank, banners = f.rank, if f.order > Training.order.none then 1 else 0
    elseif not Ranks.lasting() then
        return
    elseif troop then
        rank = Ranks.rankOf(troop.creature, Training.experience:get(troop))
        banners = if Training.banner:on(troop) then Training.banners:get(troop) else 0
    end
    -- Recruits have the line as well, it is only empty.
    local marks = bannerMark(font, banners) .. rankMark(font, rank)
    r.marks = if marks == "" then " " else marks
end

-- What becomes of both parts of a stack that a player is about to split.
local function split(e: E.Splitting, r: E.SplittingResult)
    local troop, font = e.source, "smalfont.fnt"
    local function part(there: boolean): (string, string)
        return rankMark(font, Ranks.rankOf(troop.creature, troop:parted("ranks.experience", there))),
            bannerMark(font, troop:parted("ranks.banners", there))
    end
    local rank, banners = part(false)
    local otherRank, otherBanners = part(true)
    r.text = banners .. rank .. "  <=>  " .. otherRank .. otherBanners
end

return table.freeze({count = count, split = split})
