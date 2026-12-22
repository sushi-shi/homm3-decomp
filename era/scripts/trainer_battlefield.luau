--!strict
-- TrainerX F2 during battle. Special terrain changes both bonuses and art.
local api=require("./api")
local keys=require("./keys")
local names={"Magic Plains","Cursed Ground","Holy Ground","Evil Fog","Clover Field",
    "Lucid Pools","Fiery Fields","Rocklands","Magic Clouds"}

local function input(e: api.ScreenInput,r: api.ScreenInputResult)
    if e.down and e.screen=="battle" and e.key==keys.F2 and e.localSide then
        r.action,r.entry,r.selection="trainer","terrain",-1
    end
end
local function dialog(e: api.EditDialog,r: api.EditDialogResult)
    if not e.trainer or e.command~="terrain" then return end
    if e.index>=0 then
        r.action,r.command,r.index="apply","terrain",e.index
        return
    end
    r.action,r.title="menu","Battlefield"
    local start=if e.index==-2 then 7 else 0
    local n=0
    for id=start+1,math.min(start+7,#names) do
        r.labels[n],r.options[n],r.ids[n]=names[id],"terrain",id
        n+=1
    end
    if start==0 then
        r.labels[n],r.options[n],r.ids[n]="More terrains","terrain",-2
    else
        r.labels[n],r.options[n],r.ids[n]="Random","terrain",0
        r.labels[n+1],r.options[n+1],r.ids[n+1]="Previous","terrain",-1
    end
end
return {onScreenInput=input,onEditDialog=dialog}
