"""Small scenario maps and campaigns with a text in every place that has one.

The writer follows docs/formats/maps.md, objects.md and campaigns.md by itself
and shares nothing with the reader it tests. It notes the code that it expects
for each text. The maps are for the tools; the game would not play them.
"""
import struct
import zlib

ROE, AB, SOD = 14, 21, 28


def member(data):
    stream = zlib.compressobj(9, zlib.DEFLATED, 31)
    return stream.compress(data) + stream.flush()


class Writer:
    """words: {code: text} for texts other than the usual "<code>"."""

    def __init__(self, words=None, codepage='cp1252'):
        self.words, self.codepage = words or {}, codepage
        self.out, self.codes = b'', {}

    def raw(self, *values):
        for value in values:
            self.out += value if isinstance(value, bytes) else bytes([value])

    def number(self, form, value):
        self.out += struct.pack('<' + form, value)

    def file(self, name):
        self.number('i', len(name))
        self.out += name

    def text(self, code):
        data = self.words.get(code, 'Text of %s.' % code).encode(self.codepage)
        self.codes[code] = data
        self.number('i', len(data))
        self.out += data


class MapWriter(Writer):
    def __init__(self, version=SOD, words=None, codepage='cp1252', gold=1000):
        super().__init__(words, codepage)
        self.version, self.ab, self.sod = version, version >= AB, version >= SOD
        self.gold = gold
        self.number('i', version)
        self.header()
        self.raw(bytes(18 + 9 + 4 if self.sod else 17 if self.ab else 0))
        self.number('i', 2)
        for n in (1, 2):
            self.text('rumour.%d.name' % n)
            self.text('rumour.%d' % n)
        if self.sod:
            self.heroes()
        self.raw(bytes(7 * 2 * 2 * 2))
        self.objects()
        self.number('i', 1)
        self.event('event.1')
        self.raw(bytes(124))

    def header(self):
        self.raw(1)
        self.number('i', 2)
        self.raw(1)
        self.text('map.name')
        self.text('map.description')
        self.raw(1, *([40] if self.ab else []))
        for player in range(1, 9):
            self.raw(player < 3, player < 2, 0, *([0] if self.sod else []))
            self.raw(1, *([0] if self.ab else []), 0)
            self.raw(player == 1)
            if player == 1:
                self.raw(*([1, 0] if self.ab else []), 1, 1, 0)
            self.raw(0)
            if player == 1:
                self.raw(5, 0xff)
                self.text('player.1.start.name')
            else:
                self.raw(0xff)
            if self.ab:
                self.raw(0)
                self.number('i', player == 1)
                if player == 1:
                    self.raw(9)
                    self.text('player.1.hero.9.name')
        self.raw(2, 0, 0, 5)
        self.number('i', 100)
        self.raw(2)
        self.number('h', 30)
        self.raw(0)
        self.raw(bytes(20 if self.ab else 16))
        if self.ab:
            self.number('i', 0)
        if self.sod:
            self.raw(1, 7, 0xff)
            self.text('hero.7.name')
            self.raw(0xff)
        self.raw(bytes(31))

    def heroes(self):
        for hero in range(156):
            self.raw(hero == 7)
            if hero == 7:
                self.raw(1)
                self.number('i', 3000)
                self.raw(1)
                self.number('i', 1)
                self.raw(3, 1)
                self.raw(1, bytes(38))
                self.number('h', 1)
                self.raw(bytes(2))
                self.raw(1)
                self.text('hero.7.biography')
                self.raw(0xff, 1, bytes(9), 1, bytes(4))

    def event(self, code):
        self.text(code + '.name')
        self.text(code + '.message')
        self.raw(bytes(28), 0xff, *([1] if self.sod else []), 0, bytes(2 + 2 + 16))

    def treasure(self, code):
        self.raw(1)
        self.text(code + '.message')
        self.raw(1, bytes(28 if self.ab else 21), bytes(4))

    def objects(self):
        kinds = [(5, 'artifact'), (93, 'scroll'), (79, 'resource'), (59, 'bottle'), (91, 'sign'),
                 (54, 'monster'), (34, 'hero'), (62, 'prison'), (6, 'box'), (26, 'event'),
                 (83, 'seer'), (98, 'town')]
        if self.ab:
            kinds.append((215, 'guard'))
        self.number('i', len(kinds))
        for kind, _ in kinds:
            self.file(b'any.def')
            self.raw(bytes(16))
            self.number('i', kind)
            self.number('i', 0)
            self.raw(bytes(18))
        self.number('i', len(kinds))
        for n, (kind, name) in enumerate(kinds):
            self.raw(n % 2, n // 2, 0)
            self.number('i', n)
            self.raw(bytes(5))
            place = '%d.%d.0' % (n % 2, n // 2)
            code = 'object.%s.%s' % (place, name)
            if name == 'town':
                self.town('town.' + place)
            elif name in ('sign', 'bottle'):
                self.text(code + '.text')
                self.raw(bytes(4))
            elif name == 'monster':
                self.raw(bytes(7 if self.ab else 3), 1)
                self.text(code + '.message')
                self.number('i', self.gold)
                self.raw(bytes(24), bytes(2 if self.ab else 1), bytes(4))
            elif name in ('hero', 'prison'):
                self.hero(code)
            elif name in ('seer', 'guard'):
                self.quest(code)
                if name == 'seer':
                    self.raw(1)
                    self.number('i', 500)
                    self.raw(bytes(2))
            else:
                self.treasure(code)
                self.raw(bytes({'artifact': 0, 'scroll': 4, 'resource': 8}.get(name, 0)))
                if name in ('box', 'event'):
                    self.raw(bytes(4 + 4 + 2 + 28 + 4), 1, 2, 1, 1, 0, *([0] if self.ab else []))
                    self.raw(1, 5, 1, bytes(4 if self.ab else 3), bytes(8))
                    if name == 'event':
                        self.raw(bytes(7))

    def quest(self, code):
        if not self.ab:
            self.raw(3)
            return
        self.raw(1)
        self.number('i', 5)
        self.number('i', -1)
        for field in ('proposal', 'progress', 'completion'):
            self.text('%s.%s' % (code, field))

    def hero(self, code):
        self.raw(bytes(6 if self.ab else 2), 1)
        self.text(code + '.name')
        if self.sod:
            self.raw(1)
        self.raw(bytes(4), 1, 3, 1)
        self.number('i', 1)
        self.raw(1, 1, 1, bytes(28 if self.ab else 21), 0, 1)
        size = 2 if self.ab else 1
        self.raw(b'\xff' * (size * (19 if self.sod else 18)))
        self.number('h', 1)
        self.raw(bytes(size), 0xff)
        if self.ab:
            self.raw(1)
            self.text(code + '.biography')
            self.raw(0xff)
        if self.sod:
            self.raw(1, bytes(9), 1, bytes(4))
        elif self.ab:
            self.raw(1)
        self.raw(bytes(16))

    def town(self, code):
        self.raw(bytes(5 if self.ab else 1), 1)
        self.text(code + '.name')
        self.raw(1, bytes(28 if self.ab else 21), 0, 1, bytes(12), bytes(18 if self.ab else 9))
        self.number('i', 1)
        self.event(code + '.event.1')
        self.raw(bytes(6 + 14 + 4), bytes(4 if self.sod else 3))


class CampaignWriter(Writer):
    """Three regions, of which the second has no map."""

    def __init__(self, version=6, words=None):
        super().__init__(words)
        self.number('i', version)
        self.raw(1)
        self.text('campaign.name')
        self.text('campaign.description')
        if version > 1:
            self.raw(1, *([5] if version >= 5 else []))
        maps = b''
        for n in (1, 2, 3):
            data = b''
            if n != 2:
                prefix = 'scenario.%d.' % n
                mine = {code[len(prefix):]: text for code, text in self.words.items()
                        if code.startswith(prefix)}
                writer = MapWriter(SOD if version > 5 else ROE, mine)
                data = member(writer.out)
                self.codes.update((prefix + code, text) for code, text in writer.codes.items())
            self.file(b'map%d.h3m' % n if data else b'')
            self.number('i', len(data))
            self.raw(0)
            maps += data
            if version > 1:
                self.raw(0, 1)
                self.text('scenario.%d.region' % n)
                for movie in ('prologue', 'epilogue'):
                    self.raw(1, 0, 0)
                    self.text('scenario.%d.%s' % (n, movie))
                self.raw(bytes(1 + 19 + (18 if version >= 6 else 17)))
                self.raw(1, 0, 2, 1, bytes(6), 5, bytes(6))
        self.file_data = (self.out if version == 1 else member(self.out)) + maps
