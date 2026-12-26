"""The lists of scenarios and saved games, on a folder of maps made here.

    lists.py --program heroes3 --data GAME --work DIR [--save]

The maps differ in what the list shows and sorts by, with many ties, whose
order is that of the original's sort. Among them are files that are no maps, a
player's file that hides an installed one, and translations beside their maps in
another case. Every picture, and the game that starts from the list, must be
those of lists.txt, which --save writes.
"""
import argparse
import gzip
import hashlib
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import threading
import time
import zlib

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / 'tools'))

import map_catalog
import map_text

EXPECTED = HERE / 'lists.txt'
ROE = 14
SIZES = 36, 72, 108, 144
# A map of the installed game that can be played.
PLAYED = 'Arrogance.h3m'
INTRO = '250000 exit 0\n'
SKIP = '2000 click 400 300\n' + '+1000 click 400 300\n' * 3
COLUMNS = {'players': 40, 'size': 72, 'version': 105, 'name': 215, 'victory': 325, 'loss': 358}
# These have a translation beside them.
TRANSLATED = 1, 2, 6
FILTERS = {'s': 182, 'm': 229, 'l': 276, 'xl': 323, 'all': 370}


def scenarios():
    """From the main menu through the whole list and back."""
    lines = ['+3000 click 640 75', '+2000 click 640 75', '+3000 shot scenario',
             '+200 click 505 90', '+2000 shot list']
    for page in range(1, 5):
        lines += ['+300 key PageDown', '+500 shot page-%d' % page]
    for name, x in COLUMNS.items():
        for turn in 'first', 'second':
            lines += ['+300 click %d 105' % x, '+500 shot %s-%s' % (name, turn)]
            lines += ['+300 key PageDown', '+500 shot %s-%s-page' % (name, turn)]
    for name, x in FILTERS.items():
        lines += ['+300 click %d 68' % x, '+500 shot filter-%s' % name,
                  '+300 key Down', '+500 shot filter-%s-next' % name]
    # The same folder is read once more.
    lines += ['+300 click 667 553', '+2000 click 640 75', '+3000 click 505 90', '+2000 shot list-again']
    return '\n'.join(lines) + '\n'


def typed(name):
    return ''.join('+100 key %s\n' % letter for letter in name)


def save(name):
    return ('+500 click 725 305\n+1500 click 563 377\n+3000 shot save-%s-list\n' % name.lower()
            + '+100 key Backspace\n' * 12 + typed(name)
            + '+500 click 497 550\n+3000 click 388 350\n')


# Starts the map that the list offers, saves it twice, and goes through the
# list of saved games, where one is deleted.
PLAY = ('+3000 click 640 75\n+2000 click 640 75\n+3000 shot offered\n+200 click 480 553\n+8000 shot started\n'
        '+200 click 407 380\n+2000 shot map\n' + save('ONE') + save('TWO') + save('THREE')
        + '+1000 shot saved\n+10 exit 0\n')
LOAD = ('+3000 click 640 180\n+2000 click 640 75\n+3000 shot saves\n+300 key Down\n+500 shot saves-next\n'
        '+300 key Delete\n+1500 shot delete\n+300 key Return\n+2000 shot deleted\n'
        '+300 click 667 553\n+2000 click 640 75\n+3000 shot saves-again\n'
        '+200 click 500 550\n+8000 shot loaded\n+10 exit 0\n')


# Files change while the program runs, so this one goes by the host's clock,
# with pauses long enough for a slow one.
OPEN = '+6000 click 640 75\n+4000 click 640 75\n+6000 shot %s-closed\n+200 click 505 90\n+3000 shot %s\n'
TOP = '+300 click 382 125\n' * 4 + '+500 shot top\n'
REOPENED = OPEN % ('before', 'before') + '+300 click 667 553\n+6000 shot changed\n' + OPEN % ('after', 'after') + TOP + '+1000 exit 0\n'
FRESH = OPEN % ('after', 'after') + TOP + '+1000 exit 0\n'


def text(value):
    data = value.encode('cp1252')
    return struct.pack('<I', len(data)) + data


def map_header(number, title, size, playable=True, version=ROE):
    """A map of The Restoration of Erathia up to where the list stops reading."""
    out = struct.pack('<iBiB', version, playable, size, number % 2)
    out += text(title) + text('Description %d.' % number) + bytes([number % 5])
    players = 2 + number % 7
    humans = 1 + number % players
    for player in range(8):
        out += bytes([player < humans, player < players, 0, 0xff, 0, 0, 0, 0xff])
    out += {0: b'\xff', 1: struct.pack('<BBBBi', 2, 1, 0, 6, 1000 * number),
            2: struct.pack('<BBBhi', 1, 1, 0, 13, 100)}[number % 3]
    out += {0: b'\xff', 1: struct.pack('<Bh', 2, 7 * number)}[number // 2 % 2]
    # No teams, and every hero.
    return out + bytes(1) + b'\xff' * 16 + bytes(400)


def packed(plain, start=b'\x1f\x8b\x08\0\0\0\0\0\0\x0b'):
    """As the map editor packs a map, or with another start."""
    return start + gzip.compress(plain, mtime=0)[10:]


def with_texts(plain, text):
    """As map_catalog.py puts texts into a map."""
    section = text + map_catalog.FOOTER.pack(len(text), zlib.crc32(text), map_catalog.FORMAT, map_catalog.MAGIC)
    return map_catalog.packed(plain + section, marked=True)


def translation(title, translated):
    catalog = map_catalog.Catalog()
    catalog.languages['en'] = {'map.name': (map_text.fingerprint(title.encode('cp1252')), translated)}
    return catalog.write()


def write_maps(installed, own):
    """Fills the folders of the installed game and of the player."""
    titles = {}
    for number in range(1, 61):
        # Titles that come again, some in other letters.
        title = 'Title %02d' % (number % 17)
        titles[number] = title.upper() if number % 4 == 0 else title
        # A translated text must not be another map's untranslated one.
        if number in TRANSLATED:
            titles[number] = 'Own title %d' % number
        (installed / ('Map %02d.h3m' % number)).write_bytes(
            packed(map_header(number, titles[number], SIZES[number % 4], playable=number % 10 != 3)))
    installed.joinpath('LOUD.H3M').write_bytes(packed(map_header(61, 'Loud extension', 72)))
    installed.joinpath('plain.h3m').write_bytes(map_header(62, 'Not compressed', 72))
    installed.joinpath('outdated.h3m').write_bytes(packed(map_header(63, 'Outdated', 72, version=99)))
    installed.joinpath('unnamed.h3m').write_bytes(packed(map_header(64, '', 72)))
    installed.joinpath('letters.h3m').write_bytes(packed(map_header(65, 'Caf\xe9 \xfcber', 72)))
    installed.joinpath('repacked.h3m').write_bytes(
        packed(map_header(68, 'Packed by another program', 108), start=b'\x1f\x8b\x08\0\1\2\3\4\2\x03'))
    installed.joinpath('texts.h3m').write_bytes(
        with_texts(map_header(69, 'With texts inside', 108), translation('With texts inside', 'A text from inside')))
    installed.joinpath('cut.h3m').write_bytes(packed(map_header(66, 'Cut off', 72)[:60]))
    installed.joinpath('noise.h3m').write_bytes(b'This is no map. ' * 40)
    installed.joinpath('empty.h3m').write_bytes(b'')
    installed.joinpath('readme.txt').write_bytes(b'Not listed.')
    installed.joinpath('Map 01.lang').write_bytes(translation(titles[1], 'Translated 1'))
    installed.joinpath('MAP 02.LANG').write_bytes(translation(titles[2], 'Translated 2'))
    # The player's copy hides the installed one, and his translation is read
    # for an installed map.
    own.joinpath('map 05.H3M').write_bytes(packed(map_header(5, "The player's own", 144)))
    own.joinpath('map 06.lang').write_bytes(translation(titles[6], 'Translated 6'))
    own.joinpath('only.h3m').write_bytes(packed(map_header(67, 'Only the player has it', 36)))


def rows(shot):
    """The rows of the list alone: the picture behind the window is any of several."""
    data = shot.read_bytes()[54:]
    return [data[(599 - y) * 2400 + 3 * 25:][:3 * 350] for y in range(122, 572)]


class Game:
    def __init__(self, program, data, work):
        self.program, self.work = program, pathlib.Path(work).resolve()
        shutil.rmtree(self.work, ignore_errors=True)
        self.user = self.work / 'user'
        self.data = self.work / 'game'
        (self.data / 'Maps').mkdir(parents=True)
        (self.user / 'maps').mkdir(parents=True)
        self.found = {}
        for part in pathlib.Path(data).resolve().iterdir():
            if part.name.lower() in ('data', 'mp3'):
                (self.data / part.name).symlink_to(part)
            elif part.name.lower() == 'maps':
                self.played = next((file for file in part.iterdir()
                                    if file.name.lower() == PLAYED.lower()), None)

    def play(self, name, replay, real_clock=False, meanwhile=None):
        shots = self.work / name
        shots.mkdir()
        script = self.work / (name + '.replay')
        script.write_text(replay)
        environment = dict(os.environ, HOMM3_DATA=str(self.data), HOMM3_USER_DATA=str(self.user),
                           HOMM3_INPUT_REPLAY=str(script), HOMM3_SCREENSHOT=str(shots) + os.sep,
                           HOMM3_INPUT_RECORD='off', SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
        if real_clock:
            environment['HOMM3_REAL_CLOCK'] = '1'
        if meanwhile:
            threading.Thread(target=meanwhile, args=(shots,), daemon=True).start()
        with open(self.work / (name + '.txt'), 'wb') as output:
            status = subprocess.run([self.program], cwd=self.work, env=environment, stdout=output,
                                    stderr=output, timeout=600).returncode
        if status:
            sys.exit('%s ended with %d, see %s' % (name, status, output.name))
        if real_clock:
            return {shot.stem: rows(shot) for shot in shots.glob('*.bmp')}
        for shot in sorted(shots.glob('*.bmp')):
            # The pixels alone.
            self.found['%s/%s' % (name, shot.stem)] = hashlib.sha256(shot.read_bytes()[54:]).hexdigest()[:20]

    def change_maps(self, shots):
        """Once the list was shown: another map under the same name, one with
        another date alone, a new one and one less."""
        while not (shots / 'before.bmp').exists():
            time.sleep(0.05)
        time.sleep(1.5)
        maps = self.data / 'Maps'
        (maps / 'Map 04.h3m').write_bytes(packed(map_header(4, 'Another map now', 144)))
        same = (maps / 'Map 08.h3m').stat()
        (maps / 'Map 08.h3m').write_bytes(packed(map_header(8, 'TITLE 80', SIZES[0])))
        os.utime(maps / 'Map 08.h3m', (same.st_atime, same.st_mtime + 60))
        (maps / 'Added.h3m').write_bytes(packed(map_header(70, 'Added', 36)))
        (maps / 'Map 12.h3m').unlink()
        (maps / 'Map 16.lang').write_bytes(translation('TITLE 16', 'Translated 16'))

    def note_saves(self):
        """What the saved games hold, which includes all that was drawn by lot."""
        folder = next(path for path in self.user.iterdir() if path.name.lower() == 'games')
        for path in sorted(folder.iterdir(), key=lambda path: path.name.lower()):
            # Not as gzip: the game's checksum of a saved game is wrong.
            plain = zlib.decompressobj(-15).decompress(path.read_bytes()[10:])
            self.found['saved/' + path.name.lower()] = hashlib.sha256(plain).hexdigest()[:20]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--program', required=True)
    parser.add_argument('--data', default='')
    parser.add_argument('--work', required=True)
    parser.add_argument('--save', action='store_true')
    args = parser.parse_args()
    if not args.data:
        print('skipped: HOMM3_DATA is not set')
        return 0
    game = Game(args.program, args.data, args.work)
    if not game.played:
        print('skipped: the installed game has no ' + PLAYED)
        return 0
    write_maps(game.data / 'Maps', game.user / 'maps')
    # The first start plays movies that nothing skips.
    game.play('first', INTRO)
    game.play('scenarios', SKIP + scenarios() + '+10 exit 0\n')
    shutil.copyfile(game.played, game.data / 'Maps' / PLAYED)
    game.play('play', SKIP + PLAY)
    game.note_saves()
    game.play('load', SKIP + LOAD)
    # The list as the folder is now, not as it was at the first look.
    reopened = game.play('reopened', SKIP + REOPENED, real_clock=True, meanwhile=game.change_maps)
    fresh = game.play('fresh', SKIP + FRESH, real_clock=True)
    if any(shots[name] == shots[name + '-closed']
           for shots, name in ((reopened, 'before'), (reopened, 'after'), (fresh, 'after'))):
        print('the list did not open, see %s' % game.work)
        return 1
    if reopened['before'] == fresh['after'] or any(reopened[name] != fresh[name] for name in ('after', 'top')):
        print('the list does not follow the changes of the folder, see %s' % (game.work / 'reopened'))
        return 1
    if args.save:
        EXPECTED.write_text(''.join('%s %s\n' % item for item in game.found.items()))
        print('%d pictures and saved games noted' % len(game.found))
        return 0
    expected = dict(line.split() for line in EXPECTED.read_text().splitlines())
    wrong = [name for name in sorted(expected.keys() | game.found.keys())
             if expected.get(name) != game.found.get(name)]
    print('%d pictures and saved games, %d differ from the expected ones: %s'
          % (len(expected), len(wrong), ' '.join(wrong) or 'none'))
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
