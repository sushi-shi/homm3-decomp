"""Change an option in the game and stop the process before it can shut down."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


def check(program, data, user):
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
player_name = "Grün"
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
    assert options['network']['player_name'] == 'Grün'
    assert options['network']['system_id'] == 'T42'
    replay.write_text('4000 exit 0\n', encoding='ascii')
    os.utime(path, (1000000000, 1000000000))
    modified = path.stat().st_mtime_ns
    subprocess.run(command, env=environment, timeout=45, check=True)
    assert path.read_bytes() == before and path.stat().st_mtime_ns == modified


if __name__ == '__main__':
    if not sys.argv[2] or sys.version_info < (3, 11):
        print('skipped: the settings replay needs HOMM3_DATA and Python 3.11 or later')
        sys.exit(77)
    with tempfile.TemporaryDirectory() as work:
        check(sys.argv[1], sys.argv[2], Path(work))
