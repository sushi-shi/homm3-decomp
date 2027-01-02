"""Import the same installed scenario twice and edit a mixed-script filename.
No localized release or language packs are needed.
"""
import gzip
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

from maps import LOAD, SAVE, in_place
import language_pack
import map_catalog
import map_text


HERO = 'Александр'
LONG_HERO = 'Александровна'
RUMOUR = 'Я' * 200


def named_heroes(plain, encoding):
    # This Armageddon's Blade scenario has two hero objects with
    # their default names. The custom-name flag follows the object id,
    # owner and hero id. Insert the names from the last object backwards.
    names = []

    class Positions(map_text.MapReader):
        def hero(self, code):
            if code.endswith('.hero'):
                names.append(self.at + 6)
            super().hero(code)

    Positions(plain, map_text.Document('map')).read()
    assert len(names) == 2
    for offset, name in reversed(list(zip(names, (HERO, LONG_HERO)))):
        assert plain[offset] == 0
        data = name.encode(encoding)
        plain = plain[:offset] + struct.pack('<BI', 1, len(data)) + data + plain[offset + 1:]
    return plain


def scenario(plain, encoding, translate):
    name = 'Русская карта'.encode(encoding)
    # Catalogs and game strings both end at the first NUL in a padded field.
    if encoding == 'cp1251':
        name += b'\0\0'
    fields = {'map.name': name, 'map.description': 'Описание карты'.encode(encoding)}
    fields['rumour.1'] = RUMOUR.encode(encoding)
    changed = in_place(named_heroes(plain, encoding), lambda field: fields.get(field.code))
    catalog = map_catalog.Catalog('ru', 1251 if encoding == 'cp1251' else 65001)
    if translate:
        catalog.languages['en'] = {'map.name': (map_text.fingerprint(name), 'Translated title')}
    return map_catalog.with_catalog(gzip.compress(changed), catalog)


def typed(text):
    return ''.join(f'+100 key-down A U+{ord(letter):04X}\n+100 key-up A\n' for letter in text)


def check_save(path):
    # The game's own gzip trailer has no usable checksum.
    plain = zlib.decompressobj(-15).decompress(path.read_bytes()[10:])
    assert 'Русская карта'.encode() in plain and 'Русская карта'.encode('cp1251') not in plain
    assert 'Описание карты'.encode() in plain
    for name in (HERO, LONG_HERO[:12]):
        data = name.encode()
        assert struct.pack('<I', len(data)) + data in plain, name
    rumour = RUMOUR.encode()
    assert struct.pack('<I', len(rumour)) + rumour in plain


def play(program, folder, data, content):
    folder.mkdir()
    maps = folder / 'Maps'
    maps.mkdir()
    (maps / 'Grün.h3m').write_bytes(content)
    pack = folder / 'languages' / 'Café'
    pack.mkdir(parents=True)
    (pack / 'pack.ini').write_text(f'format={language_pack.PACK_FORMAT}\nname=Test\n', encoding='utf-8')
    language_pack.write_lod(pack / 'lang.lod', [('sample.txt', 2, b'Sample\r\n')])
    message = language_pack.Message('save.default_name', b'NEWGAME.gm1', 'translated', 'НОВЫЙ.gm1'.encode())
    language_pack.write_catalog(pack, [message], 'test', 'test')
    (folder / 'registry.reg').write_text(
        'REGEDIT4\r\n\r\n[HKEY_LOCAL_MACHINE\\SOFTWARE\\New World Computing\\Heroes of Might and Magic® III\\1.0]\r\n'
        '"Music Volume"=dword:00000000\r\n"First Time"=dword:00000000\r\n"Show Intro"=dword:00000000\r\n'
        '"Main Game Full Screen"=dword:00000000\r\n', encoding='utf-8')

    # Open System Options, select the pack, then replace its default save name.
    # Cursor movement, Delete and Backspace must each cross one whole character.
    steps = '''5000 click 640 75
+2000 click 640 75
+3000 shot list
+200 click 480 553
+8000 key Return
''' + '+800 key Return\n' * 6 + '''+2000 click 725 305
+2000 click 514 309
+1500 click 563 377
+1200 key End
''' + '+100 key Backspace\n' * 5 + typed('AéЖ漢🍎') + '''+100 key Left
+100 key Left
+100 key Backspace
+100 key Delete
''' + typed('壱') + '''+100 key Home
+100 key Right
+100 key Delete
+100 key End
''' + typed('Ź') + '''+800 click 497 550
+2000 key Return
+700 exit 0
'''
    replay = folder / 'keys.replay'
    env = dict(os.environ, HOMM3_USER_DATA=str(folder), HOMM3_DATA=str(data),
               HOMM3_INPUT_REPLAY=str(replay), HOMM3_INPUT_RECORD='off', HOMM3_SCREENSHOT=str(folder) + '/',
               SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')

    def run(script):
        replay.write_text(script, encoding='utf-8')
        subprocess.run([program, '/s0', '/i0'], cwd=folder, env=env.copy(), check=True, timeout=90)

    run(steps)
    saved, = folder.glob('*/*.GM1')
    assert saved.name == 'A壱🍎Ź.GM1', saved
    check_save(saved)
    listing = (folder / 'list.bmp').read_bytes()

    # Start another process so the second save exercises the save reader.
    run(LOAD + SAVE + '+2000 exit 0\n')
    second, = (path for path in folder.glob('*/*.GM1') if path != saved)
    check_save(second)
    return listing


def main(program, install):
    if not install:
        return 77
    members = language_pack.installed_members(install)
    _, _, archive, key = members['good1.h3c']
    _, maps = map_text.inflated(archive.read(key))
    plain, _ = map_text.inflated(maps)
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        data = root / 'game'
        data.mkdir()
        (data / 'Data').symlink_to(language_pack.find(install, 'Data'), target_is_directory=True)
        old = play(program, root / 'old', data, scenario(plain, 'cp1251', True))
        new = play(program, root / 'new', data, scenario(plain, 'utf-8', True))
        original = play(program, root / 'original', data, scenario(plain, 'utf-8', False))
        assert old == new and new != original, 'the list must show the same translation for both originals'


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
