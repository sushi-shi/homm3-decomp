"""Check random town preferences and conflicts."""

from support import build, command, one_module, pack


def verify(tmp, args):
    feature = dict(
        description='Random towns in the marsh.',
        definitions={'randomTowns': ['fortress']},
        events={'Ready': 'towns.inspect'},
    )
    source = one_module(tmp, 'marsh', {'marsh': feature})
    (source / 'source/towns.luau').write_text("""--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local E = require("../api/events")

local function inspect(_: E.Ready, _: E.ReadyResult)
    local castles, conflux, forts = 0, 0, 0
    for _, town in ipairs(W.game.towns) do
        if town.faction == C.faction.castle then castles += 1 end
        if town.faction == C.faction.conflux then conflux += 1 end
        if town.faction == C.faction.fortress then forts += 1 end
    end
    W.game:note("towns " .. #W.game.towns .. " fortress " .. forts .. " castle " .. castles .. " conflux " .. conflux)
end

return table.freeze({inspect = inspect})
""")
    package = tmp / 'pack'
    build(args.linker, source, package, ['marsh'], analyzer=args.analyzer)

    def rule(names):
        return dict(group='Map', description='Factions.', definitions={'randomTowns': names})

    for i, (data, error) in enumerate(
        [
            ({'marsh': rule(['neutral'])}, 'Faction'),
            ({'marsh': rule(['tower', 'tower'])}, 'distinct town factions'),
            ({'marsh': rule(['tower']), 'other': rule(['castle'])}, 'conflicting random towns'),
        ]
    ):
        case = tmp / f'bad{i}.pack'
        case.write_bytes(pack.bundle({}, data, {}))
        command([args.linker, case, ''.join(k + '\n' for k in data)], failure=error)
    print('One random faction linked. Rejected neutral, duplicate and competing faction choices.')
