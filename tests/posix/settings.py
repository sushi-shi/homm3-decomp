"""Change an option in the game and stop the process before it can shut down."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


def check(program, data, user, fixes):
    import tomllib

    path = user / 'settings.toml'
    path.write_text('''[audio]
music_volume = 0
sound_volume = 42

[display]
fullscreen = false

[game]
show_intro = false

[network]
player_name = "Grün夏🍎Александр水火風地界"
system_id = "T42"
''', encoding='utf-8')
    replay = user / 'input.replay'
    environment = dict(os.environ, HOMM3_DATA=data, HOMM3_USER_DATA=str(user),
                       HOMM3_INPUT_RECORD='off', HOMM3_INPUT_REPLAY=str(replay),
                       SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    command = [program, '/s0', '/i0']
    # F4 toggles full screen. Leave the game running long after the change.
    replay.write_text('6000 key F4\n+120000 exit 1\n', encoding='ascii')
    with subprocess.Popen(command, env=dict(environment, HOMM3_REPLAY_PACE='1')) as game:
        try:
            deadline = time.monotonic() + 45
            while time.monotonic() < deadline:
                if game.poll() is not None:
                    raise RuntimeError('the game quit before saving the change')
                if tomllib.loads(path.read_text(encoding='utf-8'))['display']['fullscreen'] is True:
                    break
                time.sleep(0.1)
            else:
                raise RuntimeError('the game did not save F4 while running')
        finally:
            game.kill()

    # Nothing at shutdown is needed to read the new settings. A second
    # startup on the complete file should not replace it.
    before = path.read_bytes()
    options = tomllib.loads(before.decode('utf-8'))
    # The template lists every preference the game wrote, including the
    # entries filled at startup. Map code pages have no fixed keys.
    template = subprocess.check_output([program, '--write-default-settings'], env=environment, timeout=15)
    defaults = tomllib.loads(template.decode('utf-8'))
    del defaults['map_code_pages']
    assert options.keys() == defaults.keys()
    for table, fields in defaults.items():
        assert options[table].keys() == fields.keys(), table
        for key, value in fields.items():
            assert type(options[table][key]) is type(value), (table, key)
    assert defaults['display']['fullscreen'] is True
    assert defaults['network']['system_id'] == ''
    assert options['display']['fullscreen'] is True
    assert options['audio']['music_volume'] == 0
    assert options['audio']['sound_volume'] == defaults['audio']['sound_volume']
    assert options['adventure']['hero_speed'] == defaults['adventure']['hero_speed']
    assert options['network']['player_name'] == 'Grün夏🍎Александр水火風地界'
    assert options['network']['system_id'] == 'T42'
    replay.write_text('4000 exit 0\n', encoding='ascii')
    os.utime(path, (1000000000, 1000000000))
    modified = path.stat().st_mtime_ns
    clean = subprocess.run(command, env=environment, timeout=45, check=True, stderr=subprocess.PIPE)
    assert b'.toml:' not in clean.stderr
    assert path.read_bytes() == before and path.stat().st_mtime_ns == modified

    # Reading text into the game must not rewrite a well-typed TOML string.
    # An escaped zero ends the name in the UI, but the file is still valid.
    path.write_text('[game]\nfirst_run = false\n[network]\nplayer_name = "Jo\\u0000hn"\n', encoding='utf-8')
    result = subprocess.run(command, env=environment, timeout=45, check=True, stderr=subprocess.PIPE)
    assert b'network.player_name' not in result.stderr
    assert tomllib.loads(path.read_text(encoding='utf-8'))['network']['player_name'] == 'Jo\0hn'

    # A warning must not make an unattended run fail. Zero is a valid map
    # encoding choice and asks the game to detect the encoding again.
    long_name = '猫' * (20 if fixes else 30) + '🍎'
    path.write_text('[game]\nfirst_run = false\nautosvae = false\nlanguage = "missing-test-pack"\n'
                    '[audio]\nmusic_volume = 99\n[network]\nsystem_id = "!"\n'
                    f'player_name = "{long_name}"\n'
                    '[map_code_pages]\n"auto.h3m" = 0\n"example.h3m" = 1251\n"bad.h3m" = 9876\n',
                    encoding='utf-8')
    result = subprocess.run(command, env=environment, timeout=45, check=True, stderr=subprocess.PIPE)
    warnings = result.stderr.decode('utf-8', errors='replace')
    assert warnings.count("settings.toml:3: warning: Unknown setting 'game.autosvae'. Did you mean 'game.autosave'?") == 1
    assert 'settings.toml:4: warning: game.language' in warnings
    assert 'settings.toml:6: warning: audio.music_volume' in warnings
    assert 'settings.toml:8: warning: network.system_id' in warnings
    action = 'Shortening to 20 characters.' if fixes else "The limit is 30 characters. Using 'Player'."
    assert warnings.count('network.player_name') == 1
    assert f'settings.toml:9: warning: network.player_name is too long. {action}' in warnings
    assert 'settings.toml:13: warning: map_code_pages."bad.h3m"' in warnings
    assert 'auto.h3m' not in warnings and 'example.h3m' not in warnings
    updated = tomllib.loads(path.read_text(encoding='utf-8'))
    assert updated['game']['autosave'] == defaults['game']['autosave'] and updated['game']['autosvae'] is False
    assert updated['audio']['music_volume'] == defaults['audio']['music_volume']
    assert updated['game']['language'] == 'missing-test-pack'
    assert updated['network']['player_name'] == long_name


if __name__ == '__main__':
    if not sys.argv[2] or sys.version_info < (3, 11):
        print('skipped: the settings replay needs HOMM3_DATA and Python 3.11 or later')
        sys.exit(77)
    with tempfile.TemporaryDirectory() as work:
        check(sys.argv[1], sys.argv[2], Path(work), '--fixes' in sys.argv[3:])
