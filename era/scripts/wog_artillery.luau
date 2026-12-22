--!strict
-- WoG 201. Open with one shot from a single ballista at the target
-- with the highest fight value that can be removed by the shot.
local api = require("./api")
local function opening(e: api.OpeningShot,r: api.OpeningShotResult)
    if e.artillery<1 then return end
    local best=0
    for i=0,20 do
        if e.targets[i]>best then
            best=e.targets[i]
            r.target=i
            r.factor=e.artillery
        end
    end
end
return {onOpeningShot=opening}
