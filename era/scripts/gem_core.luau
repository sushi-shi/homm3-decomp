--!strict
--@library
-- GEM's switches are profile defaults. A saved map can override them.
-- The game sends screen and battle events directly to subscribed modules.
local api=require("./api")
local flag=table.freeze({
    upgrade=1,research=2,controlled=4,skipSiege=8,ally=16,enemy=32,
    skills=64,parts=128,adventure=256,
})
local function options(value:number):number
    return if value>=0 then value else bit32.band(api.profile.gem_settings or 511,511)
end
local function enabled(value:number,mask:number):boolean
    return bit32.btest(options(value),mask)
end
return table.freeze({options=options,enabled=enabled,flag=flag})
