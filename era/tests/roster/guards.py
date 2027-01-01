"""Exercise the same roster in authored encounters and in the map generator."""

from support import HERE, build, command, one_module, pack, require

TOWNS = 'castle rampart tower inferno necropolis dungeon stronghold fortress conflux neutral'.split()


def sources(tmp, shift, generate, replace):
    _, modules = pack.collect([HERE / 'example'])
    base = modules['marsh_scouts']['definitions']['roster']['marshScout']
    roster = {}
    for town in TOWNS:
        for i, value in enumerate([70, 120, 200, 320, 520, 800, 1400], 1):
            roster[f'{town}Scout{i}'] = dict(base, faction=town, tier=i, value=value, band=[2, 4])
    pool = dict(units=sorted(roster))
    if replace:
        pool['replace'] = True
    if generate:
        pool['generation'] = True
    feature = dict(
        description='A complete roster.',
        definitions=dict(roster=roster, wanderers=pool),
        events={'Ready': 'observe.ready'},
    )
    if generate is None:
        del feature['definitions']['wanderers']
    data = {'scouts': feature}
    for start in range(0, shift, 150):
        data[f'earlier{start}'] = dict(
            description='Disabled names.',
            definitions={'roster': {f'alpineScout{i}': base for i in range(start, min(start + 150, shift))}},
        )
    folder = one_module(tmp, 'project', data)
    (folder / 'source/observe.luau').write_text("""--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local E = require("../api/events")

local function ready(_: E.Ready, _: E.ReadyResult)
    if not W.game.generated then return end
    local guards = W.game:objects(C.object.monster)
    for _, band in ipairs(guards) do
        assert(W.game:creature(band.subtype))
    end
    W.game:note("valid generated guards " .. #guards)
end

return table.freeze({ready = ready})
""")
    return folder, data


def verify(tmp, args):
    first = pack.domains.CREATURE.names['count']
    total = len(TOWNS) * 7
    highest = pack.domains.CREATURE_ROWS - total - first

    def test(name, shift, generate, replace):
        dest = tmp / name
        source, data = sources(dest, shift, generate, replace)
        package = dest / 'pack'
        ids = build(args.linker, source, package, ['scouts'], analyzer=args.analyzer)
        selected = {ids[k] for k in data['scouts']['definitions']['roster']}
        require(
            selected == set(range(first + shift, first + shift + total)), 'Non-contiguous generated roster'
        )
        print(f'{name} linked {len(selected)} creatures from {min(selected)} to {max(selected)}')

    test('original', 0, True, True)
    test('shifted', highest, True, True)
    test('mixed', 64, True, False)
    test('ordinary', 64, False, True)
    test('off', 64, None, False)
    _, data = sources(tmp / 'invalid', 0, True, True)
    data['scouts'].pop('events')
    data['scouts']['group'] = 'Scouting'
    data['scouts']['definitions']['wanderers']['generation'] = 'yes'
    bad = tmp / 'invalid.pack'
    bad.write_bytes(pack.bundle({}, data, {}))
    command([args.linker, bad, 'scouts\n'], failure='expected an explicit grant')
    print('Rejected a non-boolean generation switch.')
