"""The game and editors can describe their options before host startup."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile


def generate(program, filename, work, env):
    command = [program, '--write-default-settings']
    options = dict(cwd=work, env=env, capture_output=True, timeout=20)
    printed = subprocess.run(command, check=True, **options)
    assert not printed.stderr, printed.stderr
    output = work / ('default ' + filename)
    subprocess.run(command + [output], check=True, **options)
    text = output.read_text(encoding='utf-8')
    assert text == printed.stdout.decode('utf-8').replace('\r\n', '\n')

    unexpected = work / 'unexpected.toml'
    invalid = subprocess.run(command + [unexpected, 'extra'], **options)
    assert invalid.returncode != 0 and not unexpected.exists()

    # A bad file may be the player's only copy. Never replace it.
    output.write_bytes(b'[unfinished')
    refused = subprocess.run(command + [output], **options)
    assert refused.returncode != 0 and output.read_bytes() == b'[unfinished'
    return text


def check(game, editor, campaign, work):
    import tomllib

    user = work / 'player'
    env = dict(os.environ, HOMM3_DATA=str(work / 'missing'), HOMM3_USER_DATA=str(user),
               HOMM3_INPUT_REPLAY=str(work / 'missing.replay'), SDL_VIDEODRIVER='missing')
    text = generate(game, 'settings.toml', work, env)
    settings = tomllib.loads(text)
    assert type(settings['audio']['music_volume']) is int
    assert settings['adventure']['hero_speed'] == 2 and settings['combat']['speed'] == 0
    assert settings['display']['fullscreen'] is True and settings['game']['show_intro'] is True
    assert settings['game']['first_run'] is True and settings['game']['language'] == ''
    assert settings['network']['player_name'] == 'Player' and settings['network']['system_id'] == ''
    assert settings['benchmark']['blit'] == 0
    assert settings['map_code_pages'] == {}
    example = tomllib.loads(text.replace('# "arrogance.h3m"', '"arrogance.h3m"'))
    assert example['map_code_pages']['arrogance.h3m'] == 1251

    text = generate(editor, 'map-editor.toml', work, env)
    profile = tomllib.loads(text)
    assert profile['files']['recent'] == []
    assert profile['editing']['autosave_minutes'] == 0
    assert profile['view']['toolbar'] is True and profile['view']['grid'] is False
    assert profile['window']['width'] > 0 and profile['window']['maximized'] is False
    assert 'left' not in profile['window'] and 'top' not in profile['window']
    placed = tomllib.loads(text.replace('# left =', 'left =').replace('# top =', 'top ='))
    assert placed['window']['left'] == placed['window']['top'] == 0

    text = generate(campaign, 'campaign-editor.toml', work, env)
    assert tomllib.loads(text)['files']['recent'] == []
    assert not user.exists()


if __name__ == '__main__':
    if sys.version_info < (3, 11):
        print('skipped: checking TOML needs Python 3.11 or later')
        sys.exit(77)
    with tempfile.TemporaryDirectory() as folder:
        check(*sys.argv[1:], Path(folder))
