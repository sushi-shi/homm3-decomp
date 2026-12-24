#!/usr/bin/env python3
"""check_messages - is every string the game shows behind a code?

    python3 tools/check_messages.py [--list]

Text compiled into the game is named by a code, Tr("combat.luck.always"),
and written once, in locales/messages.def (docs/localization.md). This
reads the sources of the game and fails on

  - a string literal that is neither a code, nor what is plainly no text (a
    file's name, a format without words), nor covered by a rule of
    locales/not_translated.txt, which gives the reason;
  - a code that messages.def does not define, or that no source uses;
  - two messages with one code;
  - a rule that covers nothing any more.

Literals of debug builds and in comments do not count. --list prints the
literals each rule covers.

The registry follows the messages.def of the Heroes II port, and the
scanner of literals its tools/localization_inline_audit.py.
"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
SOURCES = ('src/Game', 'src/ResourceManager', 'src/Platform/Windows')
# What the game compiles of the map editor: the random map generator.
SHARED = ('src/Editor/objecttype.cpp', 'src/Editor/random_object_placer.cpp',
          'src/Editor/rmg.cpp', 'src/Editor/rmg_support.cpp', 'src/Editor/rmg_river.cpp',
          'src/Editor/rmg_road.cpp', 'src/Editor/rmg_terrain.cpp', 'src/Editor/rmg_voronoi.cpp')
REGISTRY = 'locales/messages.def'
RULES = 'locales/not_translated.txt'

TOKEN = re.compile(r'//(?:\\\n|[^\n])*|/\*.*?\*/|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)+\'', re.S)
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
# What takes a code, as the last thing before the literal: Tr(, or a function
# with other arguments first, MessageOf(language, .
TAKES_CODE = re.compile(r'\b(?:(?:Tr|English|HOMM3_CODE)\(|(?:MessageOf|IsMessage|MadeWithMessage)\(\w+,)\s*$')
CODE = re.compile(r'^[a-z0-9_]+(?:\.[a-z0-9_]+)+$')
CONVERSION = re.compile(r'%(?:\d+\$)?[-+#0 ]*\d*(?:\.\d+)?[hlI]*[diouxXcsSfegEGp%]')
FILE = re.compile(r'^[\w .\\*%$:/()+-]*\.(?:pcx|def|txt|fnt|wav|82m|lod|pal|msk|h3m|h3c|mp3|bik|smk'
                  r'|snd|vid|exe|dll|dat|hlp|bin|url|ifr|ini|[a-z]?gm[\d?%d*]*|gm1)$', re.I)


def unescape(text):
    """The bytes a C++ literal stands for, as Latin-1."""
    simple = {'n': '\n', 't': '\t', 'r': '\r', '0': '\0', 'a': '\a', 'b': '\b', 'f': '\f', 'v': '\v'}

    def one(match):
        value = match.group(1)
        if value[0] == 'x':
            return chr(int(value[1:], 16) & 0xff)
        if value[0] in '01234567':
            return chr(int(value, 8) & 0xff)
        return simple.get(value, value)
    return re.sub(r'\\(x[0-9a-fA-F]+|[0-7]{1,3}|.)', one, text, flags=re.S)


def registry(root=ROOT):
    """[(code, English)] of messages.def."""
    text = open(os.path.join(root, REGISTRY), encoding='latin-1').read()
    text = TOKEN.sub(lambda m: '' if m.group(0)[0] == '/' else m.group(0), text)
    found = []
    for match in re.finditer(r'HOMM3_MESSAGE\(\s*"([^"]+)"\s*,((?:\s*"(?:[^"\\]|\\.)*")+)\s*\)', text):
        found.append((match.group(1), unescape(''.join(LITERAL.findall(match.group(2))))))
    if text.count('HOMM3_MESSAGE(') != len(found):
        raise SystemExit('%s: %d entries, %d understood'
                         % (REGISTRY, text.count('HOMM3_MESSAGE('), len(found)))
    return found


def debug_lines(text):
    """The line numbers that only a debug build compiles."""
    stack = []
    lines = set()
    for number, line in enumerate(text.split('\n'), 1):
        directive = re.match(r'\s*#\s*(ifdef|ifndef|if|else|elif|endif)\b\s*(.*)', line)
        if directive:
            word, rest = directive.group(1), directive.group(2).strip()
            if word in ('ifdef', 'ifndef', 'if'):
                debug = {'ifdef _DEBUG': True, 'ifndef _DEBUG': False, 'ifndef NDEBUG': True,
                         'if defined(_DEBUG)': True, 'if 0': True}.get((word + ' ' + rest).strip())
                stack.append(debug)
            elif word == 'endif':
                stack.pop()
            elif stack[-1] is not None:
                stack[-1] = not stack[-1]
        elif True in stack:
            lines.add(number)
    return lines


def literals(path):
    """[(line, text before, literal)] outside comments, #includes and debug
    code; adjacent literals are joined, as the compiler joins them."""
    text = open(path, encoding='latin-1').read()
    debug = debug_lines(text)
    found = []
    end = 0
    for match in TOKEN.finditer(text):
        token = match.group(0)
        if token[0] != '"':
            continue
        line = text.count('\n', 0, match.start()) + 1
        before = text[:match.start()]
        start_of_line = before.rfind('\n') + 1
        between = TOKEN.sub(lambda m: ' ' if m.group(0)[0] == '/' else m.group(0),
                            text[end:match.start()])
        joined = found and not between.strip()
        end = match.end()
        if line in debug or before[start_of_line:].lstrip().startswith('#'):
            continue
        value = unescape(token[1:-1])
        if joined:
            found[-1] = (found[-1][0], found[-1][1], found[-1][2] + value)
        else:
            context = re.sub(r'\s+', ' ', before[max(0, match.start() - 120):])
            found.append((line, context, value))
    return found


def is_text(value):
    """Whether a literal has words: two letters in a row outside printf
    conversions, and not the name of a file."""
    return not FILE.match(value) and re.search(r'[A-Za-z\x80-\xff]{2}', CONVERSION.sub('', value))


def rules(root=ROOT):
    """[(line, files, pattern, reason)]: three fields between tabs, a file
    pattern, a regular expression for the whole literal and the reason. A
    pattern that starts with < is for the source before the literal."""
    found = []
    path = os.path.join(root, RULES)
    for number, line in enumerate(open(path, encoding='utf-8'), 1):
        line = line.rstrip('\n')
        if not line.strip() or line.startswith('#'):
            continue
        fields = re.split(r'\t+', line)
        if len(fields) != 3 or not fields[2].strip():
            raise SystemExit('%s:%d: a file, a pattern and a reason, between tabs' % (RULES, number))
        found.append((number, re.compile(fields[0] + '$'), fields[1], fields[2]))
    return found


def source_files(root=ROOT):
    for folder in SOURCES:
        for name in sorted(os.listdir(os.path.join(root, folder))):
            if name.endswith('.cpp'):
                yield folder + '/' + name
    for name in SHARED:
        yield name


def main():
    messages = registry()
    codes = {}
    errors = []
    for code, english in messages:
        if code in codes:
            errors.append('%s: the code %s is defined twice' % (REGISTRY, code))
        if not CODE.match(code):
            errors.append('%s: %s is not a code (words and dots)' % (REGISTRY, code))
        codes[code] = english
    used = set()
    allowed = rules()
    covers = {rule[0]: [] for rule in allowed}
    count = 0
    for name in source_files():
        base = os.path.basename(name)
        for line, context, value in literals(os.path.join(ROOT, name)):
            coded = TAKES_CODE.search(context)
            if coded:
                used.add(value)
                if value not in codes:
                    errors.append('%s:%d: "%s": no such code in %s'
                                  % (name, line, value, REGISTRY))
                continue
            if not is_text(value):
                continue
            count += 1
            for number, files, pattern, _ in allowed:
                if files.match(base) and (
                        re.search(pattern[1:] + r'\s*$', context) if pattern[0] == '<'
                        else re.fullmatch(pattern, value, re.S)):
                    covers[number].append((name, line, value))
                    break
            else:
                errors.append('%s:%d: "%s" is not behind a code' % (name, line, value[:90]))
    for code in codes:
        if code not in used:
            errors.append('%s: no source uses %s' % (REGISTRY, code))
    for number, _, pattern, _ in allowed:
        if not covers[number]:
            errors.append('%s:%d: covers nothing: %s' % (RULES, number, pattern))
    if '--list' in sys.argv:
        for number, _, pattern, reason in allowed:
            print('%s:%d %s (%d): %s' % (RULES, number, pattern, len(covers[number]), reason))
            for name, line, value in covers[number]:
                print('    %s:%d %r' % (name, line, value[:100]))
    for error in errors:
        print(error.encode('ascii', 'backslashreplace').decode())
    print('%d messages; %d other literals with words, each covered by one of %d reviewed rules; '
          '%d problems' % (len(messages), count, len(allowed), len(errors)))
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
