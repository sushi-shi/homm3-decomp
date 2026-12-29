--!strict
--@library
-- The body and backpack retain the game's absolute slot numbers, including gaps.
local api=require("./api")

-- One flag per distinct type. Excluding the changed position gives the layout
-- common to the instants before and after the item was put on or taken off.
local function worn(view: api.Inventory, exclude: number?): {boolean}
    local result: {boolean}=table.create(171,false)
    for slot=0,18 do
        local id=view.body[slot]
        if id>=0 and slot~=exclude then result[id]=true end
    end
    return result
end

-- Only the active player's physical clicks may change equipment.
local function selected(e: api.HeroCommand): number
    if e.control ~= "artifact" or not e.down or e.held >= 0 or e.owner < 0 or e.owner ~= e.viewer
        or (e.view ~= "hero" and e.view ~= "meeting") then return -1 end
    return e.artifact.item
end

-- A switch names one persistent bit on this hero. Confirmation repeats
-- the offered mask and state and belongs to the original listener.
local function toggle(e: api.HeroCommand, r: api.HeroCommandResult, mask: number): boolean
    if not e.right or e.artifact.packed or selected(e) < 0 or e.phase == "input" then return false end
    r.mask, r.disable = mask, not bit32.btest(e.artifact.switches,mask)
    r.action = if e.phase == "start" then "confirm" else "preference"
    return e.phase == "start"
end

return {worn=worn, selected=selected, toggle=toggle}
