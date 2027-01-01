"""Check the names, footprints and defenders of new banks."""

import copy

from support import HERE, build, command, one_module, pack, require


def verify(tmp, args):
    source = HERE / 'banks'
    _, modules = pack.collect([source])
    base = modules['reed_vault']['definitions']['banks']['reedVault']
    first = pack.domains.BANK.names['count']
    for label, change, error in [
        ('missing', {'site': {}}, 'missing sprite'),
        ('badRole', {'kind': 'cyclops'}, 'only a new bank'),
        ('empty', {'site': {**base['site'], 'footprint': ['..']}}, 'one entrance'),
        ('twice', {'site': {**base['site'], 'footprint': ['@@']}}, 'one entrance'),
        ('jagged', {'site': {**base['site'], 'footprint': ['##', '@']}}, 'invalid site footprint'),
        ('outside', {'site': {**base['site'], 'footprint': ['########@']}}, 'invalid site footprint'),
        ('owner', {'guards': ['none']}, 'guard count needs a creature'),
        ('prize', {'levels': [dict(base['levels'][0], troops=4)]}, 'prize creature'),
        ('odds', {'levels': [dict(base['levels'][0], chance=70)]}, 'do not add up'),
    ]:
        feature = copy.deepcopy(modules['reed_vault'])
        feature.pop('events')
        feature['definitions']['banks']['reedVault'].update(change)
        p = tmp / label
        p.write_bytes(pack.bundle({}, {'reed_vault': feature}, {}))
        command([args.linker, p, 'reed_vault\n'], failure=error)
    print('Rejected nine invalid bank definitions')
    for count in (1, 43, 102, 367):
        extras = {}
        # Split the larger example to keep each declaration under the literal budget.
        for start in range(0, count - 1, 100):
            rows = {
                f'annex{i}': dict(base, name=f'Archive {i}')
                for i in range(start, min(start + 100, count - 1))
            }
            extras[f'shelves_{start}'] = dict(description='More encounters.', definitions={'banks': rows})
        more = [one_module(tmp, f'extra{count}', extras)] if extras else []
        package = tmp / f'pack{count}'
        build(args.linker, source, package, ['reed_vault', *extras], more, analyzer=args.analyzer)
        _, forward = pack.collect([source, *more])
        _, reverse = pack.collect([*more, source])
        ids = pack.bank_ids(forward)
        require(
            len(ids) == count and ids == pack.bank_ids(reverse), 'Encounter numbers depend on package order'
        )
        expected = first + count - 1
        require(ids['reedVault'] == expected, 'Unexpected encounter ID')
        print(f'Linked {count} named banks with the last key at {expected}')
