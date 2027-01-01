"""Link named creature, bank and landmark references in the scenario sources of a local project.

Each .map contains an AB or SoD layout using indices into its own list of
names for each category. Only the linked .h3m files use the numbers of a particular pack.
"""

from collections import Counter
import gzip
import json
import struct

import map_text as fmt


def check(ok, message):
    if not ok:
        raise ValueError(message)


class Rewrite(fmt.MapReader):
    def __init__(self, data):
        super().__init__(data, fmt.Document('map'))
        self.changes = []

    def change(self, start, size, data):
        self.changes.append((start, start + size, data))

    def result(self):
        check(self.data[self.at :] == bytes(fmt.EDITOR_TRAILER), 'Unrecognized end of scenario')
        result = bytearray()
        at = 0
        # An insertion at the start of a field goes before its replacement.
        for start, end, data in sorted(self.changes, key=lambda x: x[:2]):
            check(at <= start <= end <= self.at, 'Overlapping map fields')
            result.extend(self.data[at:start])
            result.extend(data)
            at = end
        result.extend(self.data[at:])
        return bytes(result)


def text_fields(reader):
    return [(key, cell.data) for key, cell in reader.document.texts.items()]


class Readback(fmt.MapReader):
    def __init__(self, data):
        super().__init__(data, fmt.Document('map'))
        self.expected = []
        self.bank_ids = []
        self.landmarks = []
        self.triggers = []
        self.sprites = []
        self.sites = Counter()
        self.town_count = 0

    def town(self, code):
        self.town_count += 1
        super().town(code)

    def thing(self, code, kind, subtype):
        if kind in (17, 20, 216, 217, 218):
            (template,) = struct.unpack_from('<I', self.data, self.at - 9)
            # Some authored maps use buildings without a trigger as scenery.
            if not self.triggers[template]:
                self.sites['decorative'] += 1
            else:
                self.sites['random' if kind >= 216 else 'fixed'] += 1
        super().thing(code, kind, subtype)

    def creature(self, size, purpose):
        value = self.number('h')
        if value != -1:
            self.expected.append((purpose, value))

    def template(self, n):
        at = self.at
        kind, subtype = super().template(n)
        if kind == 16:
            self.bank_ids.append(subtype)
        if kind == 63:
            self.landmarks.append((subtype, self.data[at + 4 : self.at - 30]))
        self.triggers.append(any(self.data[self.at - 36 : self.at - 30]))
        if kind == 54:
            self.sprites.append(self.data[at + 4 : self.at - 42].decode('ascii'))
            self.expected.append(('monster', subtype))
        return kind, subtype


def write_source(stem, data, names, banks=(), landmarks=None):
    stem.parent.mkdir(parents=True, exist_ok=True)
    (stem.parent / (stem.name + '.map')).write_bytes(gzip.compress(data, mtime=0))
    keys = dict(creatures=list(names), banks=list(banks))
    if landmarks is not None:
        keys['landmarks'] = list(landmarks)
    (stem.parent / (stem.name + '.json')).write_text(json.dumps(keys, indent=2) + '\n')


def footprint(rows):
    """Align the author's grid to the anchor in the map's 8 by 6 footprint."""
    blocked = trigger = 0
    for y, row in enumerate(reversed(rows)):
        for x, cell in enumerate(reversed(row)):
            bit = 1 << (47 - 8 * y - x)
            if cell in '#@':
                blocked |= bit
            if cell == '@':
                trigger |= bit
    return ((1 << 48) - 1 - blocked).to_bytes(6, 'little') + trigger.to_bytes(6, 'little')


class Link(Rewrite):
    def __init__(self, data, names, catalog, banks, bank_ids, landmarks, sites):
        super().__init__(data)
        self.names = names
        self.catalog = catalog
        self.banks = banks
        self.bank_ids = bank_ids
        self.expected_banks = []
        self.used_banks = set()
        self.landmarks = landmarks
        self.sites = sites
        self.used_sites = set()
        self.expected_sites = []
        self.expected = []
        self.sprites = []
        self.used = set()

    def resolve(self, local, purpose):
        check(0 <= local < len(self.names), f'No name for {purpose} reference {local}')
        name = self.names[local]
        check(name in self.catalog, f'Missing creature {name} in {purpose}')
        self.used.add(name)
        number, graphic = self.catalog[name]
        self.expected.append((purpose, number))
        return number, graphic

    def creature(self, size, purpose):
        check(size == 2, 'The map compiler expects an AB or SoD source')
        index = self.number('h')
        if index != -1:
            number, _ = self.resolve(index, purpose)
            self.change(self.at - 2, 2, struct.pack('<h', number))

    def template(self, n):
        at = self.at
        kind, index = super().template(n)
        if kind == 54:
            number, graphic = self.resolve(index, 'monster')
            if graphic:
                self.change(at, self.at - 42 - at, struct.pack('<I', len(graphic)) + graphic.encode('ascii'))
            self.sprites.append(graphic or self.data[at + 4 : self.at - 42].decode('ascii'))
            self.change(self.at - 42 + 20, 4, struct.pack('<i', number))
        if kind == 16:
            check(0 <= index < len(self.banks), f'No name for bank reference {index}')
            name = self.banks[index]
            check(name in self.bank_ids, f'Missing or disabled bank {name}')
            number = self.bank_ids[name]
            self.used_banks.add(name)
            self.expected_banks.append(number)
            # Map authors can paint variants of one site, each with its own footprint.
            self.change(self.at - 42 + 20, 4, struct.pack('<i', number))
        if kind == 63:
            raw = self.data[at + 4 : self.at - 30]
            if self.landmarks is None:
                # A source without a landmark dictionary may use stock buildings only.
                check((index, None) in self.sites.values(), f'Undeclared landmark {index}')
                number = index
            else:
                check(0 <= index < len(self.landmarks), f'No name for landmark reference {index}')
                name = self.landmarks[index]
                check(name in self.sites, f'Missing or disabled landmark {name}')
                self.used_sites.add(name)
                number, site = self.sites[name]
                if site:
                    sprite = site['sprite'].encode('ascii')
                    raw = sprite + footprint(site['footprint'])
                    self.change(at, self.at - 30 - at, struct.pack('<I', len(sprite)) + raw)
                self.change(self.at - 42 + 20, 4, struct.pack('<i', number))
            self.expected_sites.append((number, raw))
        return kind, index

    def link(self):
        self.read()
        check(self.used == set(self.names), 'Unused name in scenario dictionary')
        check(self.used_banks == set(self.banks), 'Unused bank in scenario dictionary')
        check(self.used_sites == set(self.landmarks or []), 'Unused landmark in scenario dictionary')
        result = self.result()
        readback = Readback(result).read()
        check(readback.expected == self.expected, 'Incorrect creature references')
        check(readback.at == len(result) - fmt.EDITOR_TRAILER, 'Misaligned linked map')
        check(readback.sprites == self.sprites, 'Incorrect monster graphics')
        check(readback.bank_ids == self.expected_banks, 'Incorrect bank references')
        check(readback.landmarks == self.expected_sites, 'Incorrect landmarks or footprints')
        check(text_fields(readback) == text_fields(self), 'Changed scenario text')
        return result


def compile_scenes(source, out, catalog, bank_ids, sites):
    if not source.is_dir():
        return
    out.mkdir(exist_ok=True)
    used = {p.stem.casefold() for p in out.iterdir()}
    for path in source.iterdir():
        check(path.is_file() and path.suffix in ('.map', '.json'), f'Unexpected scenario file {path}')
    maps = sorted(source.glob('*.map'))
    check({f.stem for f in maps} == {f.stem for f in source.glob('*.json')}, f'Unpaired files in {source}')
    for path in maps:
        check(path.stem.casefold() not in used, f'Duplicate scenario {path.stem}')
        used.add(path.stem.casefold())
        try:
            keys = json.loads(path.with_suffix('.json').read_text())
            check(
                type(keys) is dict and set(keys) - {'landmarks'} == {'creatures', 'banks'},
                'Expected creatures, banks and optional landmarks',
            )
            for category, names in keys.items():
                check(
                    isinstance(names, list)
                    and all(isinstance(n, str) for n in names)
                    and len(names) == len(set(names)),
                    f'Expected a list of unique names in {category}',
                )
            data, tail = fmt.inflated(path.read_bytes())
            check(not tail, 'Unexpected data after scenario')
            linked = Link(
                data, keys['creatures'], catalog, keys['banks'], bank_ids, keys.get('landmarks'), sites
            ).link()
            with (out / (path.stem + '.h3m')).open('xb') as f:
                f.write(gzip.compress(linked, mtime=0))
        except (ValueError, fmt.Unreadable, OSError) as exc:
            raise ValueError(f'{path.name} - {exc}') from exc
