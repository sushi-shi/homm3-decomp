"""The texts of maps in the player's language (docs/localization.md), in the
running game.

    maps.py --program heroes3 --data GAME --packs PACKS --work DIR

It changes a map of the installed game so that a new game reads a sign and
walks into an event in a few steps, and plays it once in every form a
translation can take. What the game must show is known without looking at it:
the same screens as a map whose own texts are those of the translation.

    English map + translation, French game  ==  French map, French game
"""
import argparse
import concurrent.futures
import glob
import gzip
import itertools
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))

import map_catalog
import map_text
from language_pack import map_files

MAP = 'pirates.h3m'
CAMPAIGN_FILE = 'good1.h3c'
# The first start, whose movies nothing skips. Its settings serve the others.
FIRST = '250000 shot menu\n'
# Past the title pictures to a new game of the only map, and its opening
# message.
START = '''2000 click 400 300
+1000 click 400 300
+1000 click 400 300
+1000 click 400 300
+3000 click 640 75
+2000 click 640 75
+3000 shot scenario
+200 click 480 553
+8000 shot opening
+200 key Return
'''
# The sign beside the hero, then a step into the event.
WALK = '''+500 click 336 240
+500 click 336 240
+3000 shot sign
+200 key Return
+500 click 336 304
+500 click 336 304
+3000 shot event
+200 key Return
'''
SAVE = '''+1500 click 725 305
+1500 click 563 377
+3000 key T
+100 key E
+100 key S
+100 key T
+200 click 497 550
+3000 click 388 350
'''
LOAD = '''2000 click 400 300
+1000 click 400 300
+1000 click 400 300
+1000 click 400 300
+3000 click 640 180
+2000 click 640 75
+3000 shot saves
+200 click 500 550
+8000 shot loaded
'''
# The list of custom campaigns and the briefing of the first.
CAMPAIGN = '''2000 click 400 300
+1000 click 400 300
+1000 click 400 300
+1000 click 400 300
+3000 click 640 75
+2000 click 640 296
+3000 click 640 410
+3000 shot campaigns
+200 click 480 553
+4000 shot briefing
'''
END = '+1000 exit 0\n'
# The messages alone, without the moving water and the hero's name, which stays
# in the language the game was started in.
MESSAGES = {'sign': (285, 246, 230, 110), 'event': (250, 150, 300, 300)}


class Places(map_text.MapReader):
    """Where each part of a map starts."""

    def __init__(self, data):
        self.last, self.places = 0, {}
        super().__init__(data, map_text.Document('map'))
        self.read()

    def part(self, name=None, *rest):
        self.places[name], self.last = self.last, self.at
        return super().part(name, *rest)


def moved(plain, part, place):
    """The map with one object in another place."""
    at = Places(plain).places[part]
    return plain[:at] + bytes(place) + plain[at + 3:]


def in_place(plain, bytes_of):
    """The map with other texts: bytes_of(text) or None to keep it."""
    out, end = [], 0
    for text in map_text.read(packed(plain)).texts.values():
        new = bytes_of(text)
        if new is not None:
            out += [plain[end:text.start], struct.pack('<I', len(new)), new]
            end = text.start + 4 + len(text.data)
    return b''.join(out) + plain[end:]


def packed(plain):
    return gzip.compress(plain, mtime=0)


def encoded(text, codepage):
    """In a Chinese text the marks of code page 1252 are single bytes."""
    return b''.join(letter.encode('cp1252' if codepage in (936, 950)
                                  and ord(letter) in range(0x2013, 0x2027) else 'cp%d' % codepage)
                    for letter in text)


def named(plain, language, codepage):
    """The map with a section that only names its language."""
    return map_catalog.with_catalog(packed(plain), map_catalog.Catalog(language, codepage))


class Screen:
    """An uncompressed picture of 24 bits, bottom row first."""

    def __init__(self, path):
        data = pathlib.Path(path).read_bytes()
        self.pixels = data[struct.unpack_from('<I', data, 10)[0]:]
        self.width, self.height = struct.unpack_from('<ii', data, 18)
        assert struct.unpack_from('<H', data, 28)[0] == 24 and self.height > 0

    def area(self, x, y, width, height):
        row = (3 * self.width + 3) // 4 * 4
        return [self.pixels[(self.height - 1 - line) * row + 3 * x:][:3 * width]
                for line in range(y, y + height)]


class Test:
    def __init__(self, args):
        self.args = args
        self.failures = []
        self.settings = None
        shutil.rmtree(args.work, ignore_errors=True)
        os.makedirs(args.work)
        files = map_files(args.data)
        plain, _ = map_text.inflated(files[MAP][0][1])
        self.campaign_file = files[CAMPAIGN_FILE][0][1]
        self.plain = moved(plain, 'object.29.14.0.26', (6, 23, 0))
        self.texts = map_text.read(packed(self.plain)).texts
        self.languages = {}     # {code: (code page, {mark: translation})}
        for settings in sorted(glob.glob(os.path.join(args.packs, '*', 'pack.ini'))):
            code = os.path.basename(os.path.dirname(settings))
            page = int(re.search(rb'^codepage=(\d+)', open(settings, 'rb').read(), re.M).group(1))
            catalog = self.pack_catalog(code, MAP)
            self.languages[code] = page, dict(catalog.languages[code].values()) if catalog else {}

    def pack_catalog(self, language, file):
        path = pathlib.Path(self.args.packs, language, 'maps', file + '.lang')
        return map_catalog.read(path.read_bytes()) if path.exists() else None

    def play(self, name, replay, language='', maps={}, folder=None, status=0):
        """Runs the game and returns its folder. maps: {file name: bytes}."""
        work = os.path.join(self.args.work, name)
        user = os.path.join(folder or work, 'user')
        data = os.path.join(folder or work, 'game')
        os.makedirs(os.path.join(work, 'shots'))
        if folder is None:
            os.makedirs(os.path.join(data, 'Maps'))
            os.makedirs(user)
            for part in os.listdir(self.args.data):
                if part.lower() in ('data', 'mp3'):
                    os.symlink(os.path.join(self.args.data, part), os.path.join(data, part))
            os.symlink(self.args.packs, os.path.join(user, 'languages'))
        for file, content in maps.items():
            pathlib.Path(data, 'Maps', file).write_bytes(content)
        if self.settings:
            pathlib.Path(user, 'registry.reg').write_bytes(
                self.settings + b'"Language"="%s"\r\n' % language.encode())
        pathlib.Path(work, 'input.replay').write_text(replay + END)
        environment = dict(
            os.environ, HOMM3_DATA=data, HOMM3_USER_DATA=user, SDL_VIDEODRIVER='dummy',
            SDL_AUDIODRIVER='dummy', HOMM3_INPUT_REPLAY=os.path.join(work, 'input.replay'),
            HOMM3_SCREENSHOT=os.path.join(work, 'shots', ''),
            HOMM3_AUDIO_RENDER=os.path.join(work, 'mix.wav'))
        with open(os.path.join(work, 'output.txt'), 'wb') as output:
            result = subprocess.run([self.args.program], cwd=work, env=environment,
                                    stdout=output, stderr=output, timeout=600).returncode
        if os.path.exists(os.path.join(work, 'mix.wav')):
            os.remove(os.path.join(work, 'mix.wav'))
        if result != status:
            self.failures.append('%s: the game ended with %d, not %d\n%s' % (
                name, result, status, self.output(work)))
        return work

    @staticmethod
    def output(work):
        return pathlib.Path(work, 'output.txt').read_bytes().decode('utf-8', 'replace')

    def check(self, right, what):
        if not right:
            self.failures.append(what)

    def same(self, first, second, shots, equal=True, areas={}):
        for shot in shots:
            if not all(os.path.exists(os.path.join(work, 'shots', shot + '.bmp'))
                       for work in (first, second)):
                self.check(False, '%s and %s: no picture of the %s' % (
                    os.path.basename(first), os.path.basename(second), shot))
                continue
            one, other = (Screen(os.path.join(work, 'shots', shot + '.bmp'))
                          .area(*areas.get(shot, (0, 0, 800, 600)))
                          for work in (first, second))
            self.check((one == other) == equal, '%s and %s: %s is %s' % (
                os.path.basename(first), os.path.basename(second), shot,
                'not the same' if equal else 'the same'))

    def catalog(self, language, prefix):
        """A catalog of the map itself, whose texts start with a number, so
        that they differ from those of the language pack."""
        catalog = map_catalog.Catalog()
        _, texts = self.languages[language]
        entries = catalog.languages.setdefault(language, {})
        for code, text in self.texts.items():
            mark = map_text.fingerprint(text.data)
            if text.reader == map_text.PLAYER and mark in texts:
                entries[code] = mark, prefix + texts[mark]
        return catalog

    def translated(self, language, prefix=''):
        """The map with the texts of the language in place of its own."""
        page, texts = self.languages[language]

        def bytes_of(text):
            translation = texts.get(map_text.fingerprint(text.data))
            if text.reader == map_text.PLAYER and translation is not None:
                return encoded(prefix + translation, page)
        return named(in_place(self.plain, bytes_of), language, page)

    # --- the cases ---

    SCREENS = 'scenario', 'opening', 'sign', 'event'

    def pack(self, language):
        """The language pack's catalog, for each language."""
        shown = self.play(language, START + WALK + SAVE, language, {MAP: packed(self.plain)})
        wanted = self.play(language + '-in-place', START + WALK, language,
                           {'copy.h3m': self.translated(language)})
        self.same(shown, wanted, self.SCREENS)
        self.same(shown, os.path.join(self.args.work, 'english'), self.SCREENS, equal=False)
        # The saved game holds the map's own texts, for any other language and
        # the original game.
        saves = glob.glob(os.path.join(shown, 'user', '[Gg][Aa][Mm][Ee][Ss]', '*.GM1'))
        self.check(len(saves) == 1, '%s: %d saved games' % (language, len(saves)))
        for path in saves:
            # Not as gzip: the game's checksum of a saved game is wrong.
            save = zlib.decompressobj(-15).decompress(pathlib.Path(path).read_bytes()[10:])
            for code, text in self.texts.items():
                if text.reader == map_text.PLAYER and '.sign.' in code or code == 'map.name':
                    self.check(text.data in save, '%s: %s is not in the save' % (language, code))

    def section(self, language):
        """In the map itself and beside it, before the pack's."""
        catalog = self.catalog(language, '1. ')
        catalog.languages['xx'] = {'map.name': (0, 'Nothing')}
        inside = map_catalog.with_catalog(packed(self.plain), catalog)
        beside = self.catalog(language, '2. ').write()
        for name, prefix, maps in (
                ('inside', '1. ', {MAP: inside, 'pirates.lang': beside}),
                ('beside', '2. ', {MAP: packed(self.plain), 'pirates.lang': beside})):
            shown = self.play('%s-%s' % (name, language), START + WALK, language, maps)
            wanted = self.play('%s-%s-in-place' % (name, language), START + WALK, language,
                               {'copy.h3m': self.translated(language, prefix)})
            self.same(shown, wanted, self.SCREENS)

    def switched(self, language):
        """A game that was started and saved in English, in another language."""
        english = self.play('save-' + language, START + SAVE, '', {MAP: packed(self.plain)})
        loaded = self.play('load-' + language, LOAD + WALK, language, folder=english)
        self.same(loaded, os.path.join(self.args.work, language), MESSAGES,
                  areas=MESSAGES)
        # The language button, once for each language before this one.
        presses = 1 + list(self.languages).index(language)
        button = '+500 click 514 309\n' * presses
        live = self.play('switch-' + language, START + '+2000 click 725 305\n+1500 shot options\n'
                         + button + '+1000 click 566 495\n+1000 shot closed\n' + WALK, '',
                         {MAP: packed(self.plain)})
        self.same(live, os.path.join(self.args.work, language), MESSAGES,
                  areas=MESSAGES)

    def campaign(self, language):
        """The same for a campaign, whose section is a gzip stream of its own."""
        catalog = self.pack_catalog(language, CAMPAIGN_FILE)
        plain = self.play('campaign-%s-plain' % language, CAMPAIGN, language,
                          {'own.h3c': self.campaign_file})
        texts = catalog.languages[language]
        for code, (mark, text) in texts.items():
            texts[code] = mark, '1. ' + text
        inside = self.play('campaign-%s-inside' % language, CAMPAIGN, language, {
            'own.h3c': map_catalog.with_catalog(self.campaign_file, catalog)})
        beside = self.play('campaign-%s-beside' % language, CAMPAIGN, language, {
            'own.h3c': self.campaign_file, 'own.lang': catalog.write()})
        self.same(inside, beside, ('campaigns', 'briefing'))
        self.same(inside, plain, ('campaigns', 'briefing'), equal=False)

    def outdated(self, language):
        """The author changed a text after its translation."""
        catalog = self.catalog(language, '1. ')
        changed = in_place(self.plain, lambda text: text.data + b'!!'
                           if text.code.endswith('sign.text') else None)
        shown = self.play('outdated', START + WALK, language,
                          {'new.h3m': map_catalog.with_catalog(packed(changed), catalog)},
                          status=70)
        self.check('sign.text' in self.output(shown), 'outdated: no report of the sign')
        wanted = self.play('outdated-in-place', START + WALK, language, {'copy.h3m': named(
            in_place(self.plain, lambda text: text.data + b'!!'
                     if text.code.endswith('sign.text') else None), 'en', 1252)})
        self.same(shown, wanted, ('sign',))

    def own_page(self, language):
        """A map of another language's player, in the English game."""
        page, _ = self.languages[language]
        plain, _ = map_text.inflated(map_catalog.section_of(self.translated(language))[0])
        found = self.play('found-' + language, START + WALK, '', {'own.h3m': packed(plain)})
        told = self.play('told-' + language, START + WALK, '', {'own.h3m': named(
            plain, language, page)})
        self.check('own.h3m: code page %d: ' % page in self.output(found),
                   'found-%s: the log does not name code page %d' % (language, page))
        self.check('code page' not in self.output(told),
                   'told-%s: the log speaks of a code page that the map names' % language)
        self.same(found, told, self.SCREENS[1:])

    def run(self):
        first = self.play('first', FIRST)
        self.settings = pathlib.Path(first, 'user', 'registry.reg').read_bytes()
        self.play('english', START + WALK, '', {MAP: packed(self.plain)})
        whole = [code for code, (_, texts) in self.languages.items() if texts]
        cases = [(self.pack, code) for code in whole]
        # One language of each kind of letters.
        by_page = {self.languages[code][0]: code for code in reversed(whole)}
        later = [(case, code) for page, code in sorted(by_page.items())
                 for case in (self.section, self.campaign, self.switched, self.own_page)]
        later += [(self.outdated, code) for code in whole[:1]]
        with concurrent.futures.ThreadPoolExecutor(self.args.jobs) as pool:
            for part in cases, later:
                list(pool.map(lambda case: case[0](case[1]), part))
        return whole


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--program', required=True, type=os.path.abspath)
    parser.add_argument('--data', required=True)
    parser.add_argument('--packs', required=True)
    parser.add_argument('--work', required=True, type=os.path.abspath)
    parser.add_argument('--jobs', type=int, default=2)
    args = parser.parse_args()
    if not args.data or not args.packs:
        print('skipped: HOMM3_DATA or HOMM3_LANGUAGES is not set')
        return 0
    args.data, args.packs = os.path.abspath(args.data), os.path.abspath(args.packs)
    test = Test(args)
    whole = test.run()
    print('%d languages with this map: %s' % (len(whole), ' '.join(whole)))
    print('\n'.join(test.failures) or 'every screen is as it should be')
    return 1 if test.failures or not whole else 0


if __name__ == '__main__':
    sys.exit(main())
