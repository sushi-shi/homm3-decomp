#!/usr/bin/env python3
"""Check the roster, linked maps and rule definitions with the compiled runtime."""

import argparse
import copy
import gzip
import tempfile
from pathlib import Path

import banks
import generate
import guards
import landmarks
import marches
import projects
import towns
from scenario import write_map
from support import HERE, build, command, one_module, pack, project, require


def village_hall():
    # An isolated layer taken from the local game supplies compatible art.
    return dict(
        building='villageHall',
        x=40,
        y=100,
        sprite='tbelhall.def',
        outline='toelhall.pcx',
        hotspot='tzelhall.pcx',
    )


def negative_links(tmp, linker, modules):
    # Use the same literal reader as the actual runtime for the native checks.
    def reject(key, patch, message):
        sample = copy.deepcopy(modules)
        patch(sample['marsh_scouts']['definitions']['roster']['marshScout'])
        target = tmp / key
        target.write_bytes(pack.bundle({}, sample, {}))
        command([linker, target, 'marsh_scouts\n'], failure=message)

    reject('tier', lambda u: u.update(tier=0), 'integer out of bounds')
    reject('damage', lambda u: u.update(damage=[7, 2]), 'integer out of bounds')
    reject('cost', lambda u: u.update(cost={'mithril': 1}), 'unknown recruitment cost')
    reject('trait', lambda u: u.update(traits=['alive', 'alive']), 'repeated trait')
    reject('combat', lambda u: u.update(traits=['siegeWeapon']), 'invalid starting trait')
    reject('path', lambda u: u['appearance'].update(battle='../bad.def'), 'invalid media name')
    reject('shots', lambda u: u.update(shots=5), 'a shooter needs')
    reject('long', lambda u: u.update(name='X' * 40), 'name or label too long')
    reject('unknown', lambda u: u.update(junk=0), 'junk')
    print('Rejected nine invalid unit definitions')

    single = village_hall()
    partial = village_hall()
    del partial['outline']
    for label, layers, message in [
        ('twice', [single, single], 'repeated building'),
        ('unpaired', [partial], 'both an outline and a hotspot'),
        ('outside', [dict(single, x=800)], 'integer out of bounds'),
    ]:
        data = copy.deepcopy(modules)
        data['marsh_scouts']['definitions']['townScreens'] = {
            'conflux': dict(background='tbelback.pcx', buildings=layers)
        }
        target = tmp / label
        target.write_bytes(pack.bundle({}, data, {}))
        command([linker, target, 'marsh_scouts\n'], failure=message)
    print('Rejected duplicate buildings, an incomplete mask pair and a placement outside the town screen')


def roster(tmp, args):
    from map_units import Link, Readback

    source = HERE / 'example'
    _, modules = pack.collect([source])
    definition = modules['marsh_scouts']['definitions']['roster']['marshScout']
    negative_links(tmp, args.linker, modules)
    first = pack.domains.CREATURE.names['count']
    capacity = pack.domains.CREATURE_ROWS
    full = capacity - first

    def filled(n):
        # Individual features still have a 32,768-node literal budget.
        return {
            f'reserve{start}': dict(
                description='Reserve earlier names.',
                definitions={
                    'roster': {f'alpineScout{i}': definition for i in range(start, min(start + 200, n))}
                },
            )
            for start in range(0, n, 200)
        }

    for sample in (
        {'pikeman': definition},
        {'marshScout': definition},
        {'end': definition},
        {'2nd': definition},
        {f'alpineScout{i}': definition for i in range(full)},
    ):
        try:
            pack.roster_names(dict(modules, rival={'definitions': {'roster': sample}}))
        except ValueError:
            continue
        raise AssertionError('Accepted duplicate name or overflow')
    print('Rejected reserved, duplicate and invalid names and a capacity overflow')
    # Relink the same source at the byte sentinel, across a second byte
    # boundary and at capacity. The order of the names in the map is local.
    board = tmp / 'source.h3m'
    write_map(board, stacks=0, hero=128, army=0, fixed=0, goal=0, hero_name='Plover')
    layout = gzip.decompress(board.read_bytes())
    sentinel = 255
    for target in (first, sentinel, 511, capacity - 1):
        more = [HERE / 'probe']
        reserves = filled(target - first)
        if reserves:
            more.append(one_module(tmp, f'extra{target}', reserves))
        selected = ['marsh_scouts', 'forest_patrol', 'watch_scouts']
        result = tmp / str(target)
        ids = build(args.linker, source, result, selected, more, analyzer=args.analyzer)
        require(ids['marshScout'] == target, f'Wrong link order for {target}')
        if target == capacity - 1:
            require(sorted(ids.values()) == list(range(first, capacity)), 'Gap in the full roster')
            profile = ''.join(f'{name}\n' for name in [*selected, *reserves])
            command([args.linker, result / 'era.pack', profile])
            print(f'Enabled all {full} additions in one session')
        command([args.linker, result / 'era.pack', 'forest_patrol\n'], failure='disabled creature marshScout')
        _, reverse = pack.collect([*reversed(more), source])
        require(ids == pack.roster_ids(reverse), 'Package order changed creature IDs')
        catalogue = {'marshScout': (ids['marshScout'], 'avwscout.def')}
        linked = Link(layout, ['marshScout'], catalogue, [], {}, None, {}).link()
        seen = Readback(linked).read()
        require(seen.expected == [('victory', target), ('monster', target), ('army', target)], seen.expected)
        require(seen.sprites == ['avwscout.def'], 'The linked map kept a stale monster sprite')
        print(f'Linked scout {target} in a forward reference, objective, monster and hero army')

    # Exercise all six native readers in one session, including padding
    # before the first integer and the full-width wandering pool.
    extra = {}
    for folder, name in [
        ('banks', 'reed_vault'),
        ('looks', 'town_watch'),
        ('../../examples/river_post/mod', 'ferry_posts'),
    ]:
        _, features = pack.collect([HERE / folder])
        extra.update(features[name]['definitions'])
    extra['townScreens'] = {'conflux': dict(background='tbelback.pcx', buildings=[village_hall()])}
    extra['wanderers'] = dict(units=['marshScout'], generation=True)
    records = filled(full - 1)
    records['waterways'] = dict(
        description='A river district.', definitions=extra, events={'BandArrived': 'route.arrived'}
    )
    module = one_module(tmp, 'integration', records)
    (module / 'source/route.luau').write_text("""--!strict
local E = require("../api/events")

local function arrived(e: E.BandArrived, _: E.BandArrivedResult)
    assert(e.object:marchTo(e.destination, e.player))
end

return table.freeze({arrived = arrived})
""")
    ids = build(args.linker, source, tmp, ['marsh_scouts', 'waterways'], [module], analyzer=args.analyzer)
    require(ids['marshScout'] == capacity - 1, 'Wrong scout in the integration fixture')
    print('Linked the integration fixture at the last creature ID.')


def main():
    checks = {'roster': roster}
    for module in (banks, projects, landmarks, marches, generate, guards, towns):
        checks[module.__name__] = module.verify
    parser = argparse.ArgumentParser(description=__doc__)
    project.arguments(parser)
    parser.add_argument('--keep', type=Path, help='New directory for all test files')
    parser.add_argument(
        '--only', action='append', choices=checks, help='Select a group. Repeat to combine groups.'
    )
    args = parser.parse_args()
    project.tools(args)

    def verify(root):
        for name in dict.fromkeys(args.only or checks):
            folder = root / name
            folder.mkdir()
            checks[name](folder, args)

    if args.keep:
        args.keep.mkdir(parents=True)
        verify(args.keep.resolve())
    else:
        with tempfile.TemporaryDirectory() as where:
            verify(Path(where).resolve())


if __name__ == '__main__':
    main()
