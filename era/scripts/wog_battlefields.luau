--!strict
--@setting 0
-- WoG 68. Set to 1 to choose randomly among installed PCX variants.
local api = require("./api")
local obj = require("./ids").object
local magic: {[number]: string} = {"Magi","Curs","Holy","Evil","Clov","Luci","Fier",[9]="Clou"}
local function battlefield(e: api.Battlefield, r: api.BattlefieldResult)
    if e.quick or e.siege or e.object == obj.town or e.terrain >= 9 or e.terrain < 0 then return end
    if e.opponent and e.terrain == 8 then return end
    local kind = if e.opponent then obj.hero else e.object
    if kind == obj.dragonUtopia then r.stem = "BnUt"
    elseif kind == obj.creatureBank then r.stem = "BnNg"
    elseif kind == obj.crypt then r.stem = "BnCr"
    elseif kind == obj.mine and e.subtype == 7 then r.stem = "GrMn"
    else r.stem = magic[e.magic] or "Gr" .. tostring(e.terrain) end
end
local function variant(e: api.Backdrop, r: api.BackdropResult, setting: number)
    r.index = (if setting == 0 then e.tile else e.roll) % e.variants
end
return {onBattlefield=battlefield, onBackdrop=variant}
