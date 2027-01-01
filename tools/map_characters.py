"""Build Unicode lookup tables for importing classic map fields.

Use the same mappings as the language pack tools. Decoding a map does
not need an installed language pack or its bitmap fonts.
"""
import pathlib
import sys

import character_set


def table(page):
    if page in (936, 950):
        pairs = character_set.pairs(page)
        yield f'static constexpr u16 cp{page}[][191] = {{'
        for high in range(0x81, 0xff):
            row = (str(pairs.get(high << 8 | low, 0)) for low in range(0x40, 0xff))
            yield '    {' + ','.join(row) + '},'
    else:
        letters = bytes(range(128, 256)).decode(f'cp{page}', 'replace')
        yield f'static constexpr u16 cp{page}[] = {{'
        yield '    ' + ','.join(str(ord(c)) for c in letters)
    yield '};'


if __name__ == '__main__':
    with pathlib.Path(sys.argv[1]).open('w', encoding='ascii') as out:
        for page in (936, 950, 1250, 1251, 1252):
            print(*table(page), sep='\n', file=out)
