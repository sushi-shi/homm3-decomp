"""map_text - every text of a scenario map or campaign, by its place.

read(data) takes the bytes of a .h3m, .tut or .h3c file and gives a Document:
its texts, each with a code that says where in the map it is, and everything
else in parts, with the texts cut out.

    map.name  map.description
    player.<1..8>.start.name            the starting hero, as the list of
    player.<1..8>.hero.<id>.name        players shows it, and the others
    hero.<id>.name  hero.<id>.biography a hero the map changes for all players
    rumour.<n>  rumour.<n>.name
    object.<x>.<y>.<z>.<kind>.<field>   a sign's text, a monster's or a
                                        treasure's message, a quest's proposal
    town.<x>.<y>.<z>.name
    town.<x>.<y>.<z>.event.<n>.message  and .name
    event.<n>.message  event.<n>.name

A campaign has campaign.name, campaign.description, and for each scenario
scenario.<n>.region, .prologue and .epilogue; the texts of the scenario's own
map follow as scenario.<n>.map.name and so on.

Rumours, events and scenarios count from 1 in the order of the file. If two
fields have the same place, the later ones end in #2, #3.

The format is that of docs/formats/maps.md, objects.md and campaigns.md. The
Reader has one way to read a string, and it takes the code: a field without
one cannot be read. What follows the map must be its end, so a field that was
overlooked makes the rest of the file unreadable.
"""
import collections
import struct
import zlib

ROE, AB, SOD = 14, 21, 28
EDITOR_TRAILER = 124
# NewSMapHeader::readString (src/Game/game.cpp) refuses longer ones.
LONGEST = 0xffff

# Who reads a text.
PLAYER, EDITOR, DATA = 'player', 'editor', 'data'

# The game's substitutions before it chooses a reader (objects.md).
BASE_CLASS = {190: 143, 219: 33, 220: 53, 221: 99, 223: 21, 230: 46}
BASE_CLASS.update((n, n - 51) for n in range(165, 190))
BASE_CLASS.update((n, n - 44) for n in range(191, 206))
CLASSES = 232

MONSTERS = {54, 71, 72, 73, 74, 75, 162, 163, 164}
KINDS = {5: 'artifact', 93: 'scroll', 76: 'resource', 79: 'resource', 59: 'bottle', 91: 'sign',
         34: 'hero', 62: 'prison', 70: 'hero', 6: 'box', 26: 'event', 83: 'seer', 215: 'guard'}
KINDS.update((n, 'artifact') for n in range(65, 70))
KINDS.update((n, 'monster') for n in MONSTERS)

# Scenarios of each campaign background (src/Game/campaignmap.cpp).
REGIONS = (0, 3, 4, 3, 7, 4, 3, 3, 4, 4, 4, 4, 3, 8, 4, 5, 4, 4, 4, 12, 4)

# start: where its length lies in the stream it was read from. part: the part of
# the document it was cut out of.
Text = collections.namedtuple('Text', 'code data start reader part')


class Unreadable(Exception):
    """The file is not a map or campaign, or is damaged."""


class Document:
    """texts: {code: Text} in the order of the file. parts: {name: bytes},
    the rest of the file, piece by piece, without the texts. extra: what
    follows the map's own data in its stream, or the last scenario's in a
    campaign's file. end: where a campaign's last scenario ends in the file."""

    def __init__(self, kind):
        self.kind = kind
        self.texts = {}
        self.parts = {}
        self.extra = b''
        self.end = None
        self.version = None

    def shown(self):
        return [text for text in self.texts.values() if text.reader == PLAYER and text.data]


def seen(data):
    """The part of a string that the game keeps."""
    return data.split(b'\0')[0]


class Reader:
    def __init__(self, data, document, prefix=''):
        self.data = data
        self.at = 0
        self.document = document
        self.prefix = prefix
        self.pieces = []
        self.kept = 0
        self.waiting = []

    def take(self, count):
        if count < 0 or self.at + count > len(self.data):
            raise Unreadable('%s: the file ends at %d, before a field of %d bytes'
                             % (self.prefix or 'map', len(self.data), count))
        self.at += count
        return self.data[self.at - count:self.at]

    def instead(self, count, meaning):
        """Takes bytes that two copies of a map need not share, and puts what
        they mean into the part."""
        self.pieces.append(self.data[self.kept:self.at] + meaning)
        data = self.take(count)
        self.kept = self.at
        return data

    def u8(self):
        return self.take(1)[0]

    def number(self, form):
        return struct.unpack('<' + form, self.take(struct.calcsize(form)))[0]

    def count(self, form='i', most=100000):
        value = self.number(form)
        if not 0 <= value <= most:
            raise Unreadable('%sthere is a count of %d at %d' % (self.prefix, value, self.at))
        return value

    def text(self, code, reader=PLAYER):
        """A string of the file. `reader` is who sees it; a DATA string is a
        name of a file and stays in its part."""
        start = self.at
        length = self.number('i')
        if not 0 <= length < LONGEST:
            raise Unreadable('%s%s: a text of %d bytes at %d' % (self.prefix, code, length, start))
        data = self.take(length)
        if reader == DATA:
            return data
        self.pieces.append(self.data[self.kept:start])
        self.kept = self.at
        code, again = self.prefix + code, 1
        name = code
        while name in self.document.texts:
            again += 1
            name = '%s#%d' % (code, again)
        self.document.texts[name] = Text(name, data, start, reader, None)
        self.waiting.append(name)
        return data

    def part(self, name):
        """Ends the part of the file read since the last call."""
        self.pieces.append(self.data[self.kept:self.at])
        self.kept = self.at
        name, again = self.prefix + name, 1
        key = name
        while key in self.document.parts:
            again += 1
            key = '%s#%d' % (name, again)
        # A mark for each text keeps two that change places apart.
        self.document.parts[key] = b'\0TEXT\0'.join(self.pieces)
        for code in self.waiting:
            self.document.texts[code] = self.document.texts[code]._replace(part=key)
        self.pieces, self.waiting = [], []


class MapReader(Reader):
    """One scenario map, from its version to its last event."""

    def read(self):
        self.version = self.number('i')
        if self.version not in (ROE, AB, SOD):
            raise Unreadable('%sno map version: %d' % (self.prefix, self.version))
        self.ab, self.sod = self.version >= AB, self.version >= SOD
        self.header()
        self.before_the_terrain()
        self.take(7 * self.side * self.side * (2 if self.underground else 1))
        self.part('terrain')
        self.objects()
        for n in range(1, self.count() + 1):
            self.event('event.%d' % n)
            self.part('event.%d' % n)
        return self

    def item(self):
        return self.take(2 if self.ab else 1)

    def creature(self, size, purpose):
        """One creature reference, for tools that also read or rewrite a roster."""
        self.take(size)

    def stacks(self, count, purpose, size=None):
        for _ in range(count):
            self.creature(size or (2 if self.ab else 1), purpose)
            self.take(2)

    def army(self):
        self.stacks(7, 'army')

    def header(self):
        self.take(1)
        self.side = self.count(most=1024)
        self.underground = self.u8() != 0
        self.text('map.name')
        self.text('map.description')
        self.part('map')
        self.take(2 if self.ab else 1)
        self.part('difficulty')
        for player in range(1, 9):
            self.player('player.%d' % player)
            self.part('player.%d' % player)
        self.objectives()
        self.part('objectives')
        if self.u8():
            self.take(8)
        self.take(20 if self.ab else 16)
        if self.ab:
            self.take(self.count(most=255))
        customized = self.u8() if self.sod else 0
        self.part('heroes')
        for _ in range(customized):
            hero = self.u8()
            self.take(1)
            self.text('hero.%d.name' % hero)
            self.take(1)
            self.part('hero.%d.identity' % hero)
        self.take(31)

    def player(self, code):
        human, computer = self.take(2)
        settings = 1 + (self.sod and 1) + (2 if self.ab else 1) + 1
        if human or computer:
            self.take(settings)
        else:
            # The editor leaves the settings of a color nobody can play as
            # they were in its memory; they differ in every copy.
            self.instead(settings, b'')
        if self.u8():
            self.take(5 if self.ab else 3)
        self.take(1)
        if self.u8() != 0xff:
            self.take(1)
            self.text(code + '.start.name')
        if self.ab:
            self.take(1)
            for _ in range(self.count(most=255)):
                self.text('%s.hero.%d.name' % (code, self.u8()))

    def objectives(self):
        victory = self.u8()
        if victory != 0xff:
            self.take(2)
            item = 2 if self.ab else 1
            sizes = {0: item, 1: item + 4, 2: 5, 3: 5, 4: 3, 5: 3, 6: 3, 7: 3, 8: 0, 9: 0,
                     10: 4, 11: 0, 12: 4}
            if victory not in sizes:
                raise Unreadable('%sno victory condition: %d' % (self.prefix, victory))
            if victory == 1:
                self.creature(item, 'victory')
                self.take(4)
            else:
                self.take(sizes[victory])
        loss = self.u8()
        if loss != 0xff:
            sizes = {0: 3, 1: 3, 2: 2}
            if loss not in sizes:
                raise Unreadable('%sno loss condition: %d' % (self.prefix, loss))
            self.take(sizes[loss])

    def before_the_terrain(self):
        self.take(18 + 9 + 4 if self.sod else 17 if self.ab else 0)
        self.part('available')
        for n in range(1, self.count() + 1):
            self.text('rumour.%d.name' % n, EDITOR)
            self.text('rumour.%d' % n)
            self.part('rumour.%d' % n)
        if self.sod:
            for hero in range(156):
                if self.u8():
                    self.hero_defaults(hero)
                self.part('hero.%d' % hero)

    def hero_defaults(self, hero):
        if self.u8():
            self.take(4)
        if self.u8():
            self.take(2 * self.count())
        if self.u8():
            self.take(19 * 2)
            self.take(2 * self.count('h'))
        if self.u8():
            self.text('hero.%d.biography' % hero)
        self.take(1)
        if self.u8():
            self.take(9)
        if self.u8():
            self.take(4)

    def template(self, n):
        self.text('template.%d.image' % n, DATA)
        return struct.unpack_from('<2i', self.take(42), 16)

    def objects(self):
        templates = [self.template(n) for n in range(1, self.count() + 1)]
        self.part('templates')
        for _ in range(self.count()):
            x, y, z = self.take(3)
            template = struct.unpack('<I', self.instead(4, b''))[0]
            self.take(5)
            if template >= len(templates):
                raise Unreadable('%sno template %d for the object at %d %d %d'
                                 % (self.prefix, template, x, y, z))
            stored, subtype = templates[template]
            if not 0 <= stored < CLASSES:
                raise Unreadable('%sno class %d of the object at %d %d %d'
                                 % (self.prefix, stored, x, y, z))
            # What the number of a template means, as two copies of a map can
            # hold the templates in another order.
            self.pieces[-1] += struct.pack('<2i', stored, subtype)
            kind = BASE_CLASS.get(stored, stored)
            place = '%d.%d.%d' % (x, y, z)
            if kind in (77, 98):
                self.town('town.' + place)
            else:
                self.thing('object.%s.%s' % (place, KINDS.get(kind)), kind, subtype)
            self.part('object.%s.%d' % (place, kind))

    def treasure(self, code):
        if self.u8():
            self.text(code + '.message')
            if self.u8():
                self.army()
            self.take(4)

    def thing(self, code, kind, subtype):
        if kind == 5 or 65 <= kind <= 69:
            self.treasure(code)
        elif kind == 93:
            self.treasure(code)
            self.take(4)
        elif kind in (76, 79):
            self.treasure(code)
            self.take(8)
        elif kind in (17, 20, 42, 87, 53, 36, 88, 89, 90):
            self.take(4)
        elif kind in (59, 91):
            self.text(code + '.text')
            self.take(4)
        elif kind == 81:
            self.take(8)
        elif kind == 113:
            self.take(4 if self.ab else 0)
        elif kind == 33:
            self.take(4)
            self.army()
            self.take(9 if self.ab else 8)
        elif kind == 214:
            self.take(1)
            if self.u8() == 0xff:
                self.take(1)
        elif kind in (216, 217, 218):
            self.take(4)
            if kind != 218 and self.number('i') == 0:
                self.take(2)
            if kind != 217:
                self.take(2)
        elif kind in MONSTERS:
            self.take(7 if self.ab else 3)
            if self.u8():
                self.text(code + '.message')
                self.take(28)
                self.item()
            self.take(4)
        elif kind in (34, 62, 70):
            self.hero(code)
        elif kind in (6, 26):
            self.treasure(code)
            self.take(4 + 4 + 1 + 1 + 28 + 4)
            self.take(2 * self.u8())
            self.take((2 if self.ab else 1) * self.u8())
            self.take(self.u8())
            self.stacks(self.u8(), 'reward')
            self.take(8)
            if kind == 26:
                self.take(7)
        elif kind == 215:
            self.quest(code)
        elif kind == 83:
            if self.ab:
                self.quest(code)
            else:
                self.take(1)
            item = 2 if self.ab else 1
            sizes = {0: 0, 1: 4, 2: 4, 3: 1, 4: 1, 5: 5, 6: 2, 7: 2, 8: item, 9: 1, 10: item + 2}
            reward = self.u8()
            if reward not in sizes:
                raise Unreadable('%s%s: no reward %d' % (self.prefix, code, reward))
            if reward == 10:
                self.stacks(1, 'seer')
                self.take(2)
            else:
                self.take(sizes[reward] + 2)

    def quest(self, code):
        quest = self.u8()
        if not quest:
            return
        if quest == 5:
            self.take(2 * self.u8())
        elif quest == 6:
            self.stacks(self.u8(), 'quest', 2)
        else:
            sizes = {1: 4, 2: 4, 3: 4, 4: 4, 7: 28, 8: 1, 9: 1}
            if quest not in sizes:
                raise Unreadable('%s%s: no quest %d' % (self.prefix, code, quest))
            self.take(sizes[quest])
        self.take(4)
        for field in ('proposal', 'progress', 'completion'):
            self.text('%s.%s' % (code, field))

    def hero(self, code):
        self.take(6 if self.ab else 2)
        if self.u8():
            self.text(code + '.name')
        self.part(code)
        if not self.sod or self.u8():
            self.take(4)
        if self.u8():
            self.take(1)
        if self.u8():
            self.take(2 * self.count())
        if self.u8():
            self.army()
        self.take(1)
        if self.u8():
            size = 2 if self.ab else 1
            self.take(size * (19 if self.sod else 18))
            self.take(size * self.count('h'))
        self.take(1)
        if self.ab:
            if self.u8():
                self.part(code + '.army')
                self.text(code + '.biography')
                self.part(code + '.biography')
            self.take(1)
        if self.sod:
            if self.u8():
                self.take(9)
            if self.u8():
                self.take(4)
        elif self.ab:
            self.take(1)
        self.take(16)

    def town(self, code):
        self.take(5 if self.ab else 1)
        if self.u8():
            self.text(code + '.name')
        self.part(code)
        if self.u8():
            self.army()
        self.take(1)
        if self.u8():
            self.take(12)
        else:
            self.take(1)
        self.take(18 if self.ab else 9)
        self.part(code + '.buildings')
        for n in range(1, self.count() + 1):
            self.event('%s.event.%d' % (code, n))
            self.take(6 + 14 + 4)
            self.part('%s.event.%d' % (code, n))
        self.take(4 if self.sod else 3)

    def event(self, code):
        self.text(code + '.name', EDITOR)
        self.text(code + '.message')
        self.take(28 + 1 + (self.sod and 1) + 1 + 2 + 2 + 16)


def inflated(data):
    """(the first gzip member of data or data itself, what follows it)"""
    if data[:2] != b'\x1f\x8b':
        return data, b''
    stream = zlib.decompressobj(31)
    try:
        plain = stream.decompress(data) + stream.flush()
    except zlib.error as error:
        raise Unreadable('damaged compressed data: %s' % error)
    return plain, stream.unused_data


def read_map(data, document, prefix=''):
    """Reads a map's plain bytes into the document. Returns what follows."""
    reader = MapReader(data, document, prefix).read()
    end = reader.at
    if data[end:end + EDITOR_TRAILER] == bytes(EDITOR_TRAILER):
        end += EDITOR_TRAILER
    return data[end:]


def read_campaign(data, document):
    head, members = inflated(data)
    compact = head[:4] == b'\1\0\0\0'
    reader = Reader(head, document)
    document.version = reader.number('i')
    if document.version not in (1, 4, 5, 6):
        raise Unreadable('no campaign version: %d' % document.version)
    region = reader.u8()
    if not 0 < region < len(REGIONS):
        raise Unreadable('no campaign map %d' % region)
    scenarios = REGIONS[region]
    reader.text('campaign.name')
    reader.text('campaign.description')
    reader.part('campaign')
    if not compact:
        reader.take(2 if document.version >= 5 else 1)
        reader.part('campaign.options')
    sizes = []
    for n in range(1, scenarios + 1):
        code = 'scenario.%d' % n
        file = reader.text(code + '.file', DATA)
        # The size of the packed map changes with its texts.
        size = struct.unpack('<I', reader.instead(4, b''))[0]
        reader.pieces[-1] += bytes([size > 0])
        sizes.append((n, size, file))
        reader.take(1 if compact else (scenarios + 7) // 8)
        if not compact:
            scenario(reader, code, document.version)
        reader.part(code)
    if compact:
        members = head[reader.at:]
    elif head[reader.at:].strip(b'\0'):
        raise Unreadable('%d bytes follow the last scenario of the header'
                         % (len(head) - reader.at))
    at = 0
    for n, size, file in sizes:
        if not size:
            continue
        plain, rest = inflated(members[at:at + size])
        at += size
        if at > len(members) or rest:
            raise Unreadable('scenario %d is not %d bytes long' % (n, size))
        extra = read_map(plain, document, 'scenario.%d.' % n)
        if extra.strip(b'\0'):
            raise Unreadable('scenario %d is followed by %d bytes' % (n, len(extra)))
    document.end = len(data) - len(members) + at
    document.extra = members[at:]


def scenario(reader, code, version):
    reader.take(2)
    reader.text(code + '.region')
    for movie in ('prologue', 'epilogue'):
        if reader.u8():
            reader.take(2)
            reader.text('%s.%s' % (code, movie))
    reader.take(1 + 19 + (18 if version >= 6 else 17))
    options = reader.u8()
    if options == 1:
        reader.take(1)
        for _ in range(reader.u8()):
            bonus = reader.u8()
            if bonus > 7:
                raise Unreadable('%s: no bonus %d' % (code, bonus))
            reader.take((3, 6, 1, 4, 3, 6, 4, 5)[bonus])
    elif options == 2:
        reader.take(2 * reader.u8())
    elif options == 3:
        reader.take(3 * reader.u8())
    elif options:
        raise Unreadable('%s: no starting options %d' % (code, options))


def read(data):
    """The Document of a map's or campaign's file."""
    head, _ = inflated(data)
    if len(head) < 4:
        raise Unreadable('%d bytes' % len(head))
    version = struct.unpack_from('<i', head)[0]
    if version in (1, 4, 5, 6):
        document = Document('campaign')
        read_campaign(data, document)
    else:
        document = Document('map')
        document.version = version
        document.extra = read_map(head, document)
    return document


def fingerprint(data):
    """64-bit FNV-1a of a text as the game keeps it: the same in the game
    (src/Game/maptext.cpp), which has no better hash in every build."""
    value = 0xcbf29ce484222325
    for byte in seen(data):
        value = (value ^ byte) * 0x100000001b3 & 0xffffffffffffffff
    return value
