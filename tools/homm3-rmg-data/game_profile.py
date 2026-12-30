"""Clang arguments for New World's shared game and generator sources.

GameTables, GameRules and Heroes3 now use the same C++17 profile. Read
their include order from homm3_game_cpp. The extractor needs no platform
libraries, window system or configured game build.
"""
import os
from pathlib import Path
import re
import shlex


class Profiles:
    def __init__(self, root: Path):
        self.path = root / 'cmake/game.cmake'
        game = re.search(r'function\(homm3_game_cpp\s+target\)(.*?)endfunction\(\)',
                         self.path.read_text(), re.DOTALL)
        includes = game and re.search(
            r'target_include_directories\(\$\{target\}\s+PRIVATE\s+([^)]+)\)', game[1])
        if not includes:
            raise ValueError(f'{self.path}: no shared game include paths')
        directories = shlex.split(includes[1], comments=True)
        prefix = '${PROJECT_SOURCE_DIR}/'
        if not directories or any(not item.startswith(prefix) for item in directories):
            raise ValueError(f'{self.path}: expected game includes relative to PROJECT_SOURCE_DIR')
        # Nix supplies the same system and standard library headers to
        # Clang's Python bindings and to bindgen.
        self.args = [
            *shlex.split(os.environ.get('BINDGEN_EXTRA_CLANG_ARGS', '')),
            '-x', 'c++', '-std=c++17', '-fsigned-char', '-fwrapv',
            '-fno-strict-aliasing', '-mms-bitfields', '-ffp-contract=off',
            '-DNDEBUG', '-DHOMM3_FIX_BUGS=0',
            '-D_LIBCPP_ENABLE_CXX17_REMOVED_AUTO_PTR',
            '-D_LIBCPP_ENABLE_CXX17_REMOVED_BINDERS',
            '-D_LIBCPP_ENABLE_CXX17_REMOVED_UNARY_BINARY_FUNCTION',
            *(f'-I{root / directory.removeprefix(prefix)}' for directory in directories),
        ]

    def for_source(self, path: Path) -> list[str]:
        return self.args
