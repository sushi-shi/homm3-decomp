"""Expand build-host exporter inputs from ordinary game translation units.

Clang selects definitions and expression boundaries using the game project's
Windows profiles (src/Game/CMakeLists.txt, read by game_profile.py). The host
compiler evaluates their initializer expressions; this tool does not implement
C++ arithmetic, layout, preprocessing or constructor execution. Only explicit
template directives are text-matched, never game declarations.
"""
from pathlib import Path
import re
import sys

import clang.cindex as cx

ROOT = Path(__file__).resolve().parents[2]


def qualified(cursor):
    names = []
    while cursor and cursor.kind != cx.CursorKind.TRANSLATION_UNIT:
        if cursor.spelling:
            names.append(cursor.spelling)
        cursor = cursor.semantic_parent
    return '::'.join(reversed(names))


def one(values, context):
    values = list(values)
    if len(values) != 1:
        raise ValueError(f'{context}: expected one definition/expression, got {len(values)}')
    return values[0]


def text(cursor):
    start, end = cursor.extent.start, cursor.extent.end
    if not start.file or start.file != end.file or start.offset >= end.offset:
        raise ValueError(f'{cursor.location}: expression has no contiguous source range')
    return Path(start.file.name).read_bytes()[start.offset:end.offset].decode('utf-8')


def error_bodies(tu, path, diagnostics):
    """Locate errors wholly inside source function bodies, or reject the TU.

    Header, signature and file-scope errors can invalidate types everywhere.
    An error inside an unrelated body does not invalidate a clean function's
    explicit local array type. Never recover declarations from that bad body.
    """
    callable_kinds = {cx.CursorKind.FUNCTION_DECL, cx.CursorKind.CXX_METHOD,
                      cx.CursorKind.CONSTRUCTOR, cx.CursorKind.DESTRUCTOR,
                      cx.CursorKind.CONVERSION_FUNCTION, cx.CursorKind.FUNCTION_TEMPLATE}
    bodies = []
    pending = list(tu.cursor.get_children())
    while pending:
        cursor = pending.pop()
        if not cursor.location.file or Path(cursor.location.file.name).resolve() != path:
            continue
        children = list(cursor.get_children())
        pending.extend(children)
        if cursor.kind in callable_kinds:
            bodies.extend((c.extent.start.offset, c.extent.end.offset)
                          for c in children if c.kind == cx.CursorKind.COMPOUND_STMT)
    bad = set()
    for diagnostic in diagnostics:
        location = diagnostic.location
        if not location.file or Path(location.file.name).resolve() != path:
            return None
        owners = [(start, end) for start, end in bodies
                  if start <= location.offset < end]
        if not owners:
            return None
        bad.update(owners)
    return bad


class Sources:
    def __init__(self, root, profiles):
        self.root = root
        self.profiles = profiles
        self.units = {}
        self.dependencies = set()
        # Every extracted expression; the enums it names join the header.
        self.expressions = []

    def translation_unit(self, filename):
        if filename not in self.units:
            path = (self.root / filename).resolve()
            tu = cx.Index.create().parse(str(path), args=[
                *self.profiles.for_source(path), '-ferror-limit=0'],
                options=cx.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD)
            errors = [d for d in tu.diagnostics if d.severity >= cx.Diagnostic.Error]
            # VC6 permits constructs Clang rejects in unrelated function bodies.
            # Header/file-scope errors invalidate the TU; an erroneous body must
            # never supply an extracted declaration or recipe.
            bad = error_bodies(tu, path, errors) if errors else set()
            if bad is None:
                raise ValueError('\n'.join(map(str, errors)))
            self.dependencies.add(path)
            self.dependencies.update(Path(i.include.name).resolve() for i in tu.get_includes())
            definitions = {}

            def visit(node):
                for child in node.get_children():
                    if not child.location.file or Path(child.location.file.name).resolve() != path:
                        continue
                    if child.is_definition() and child.kind in (
                            cx.CursorKind.VAR_DECL, cx.CursorKind.CXX_METHOD,
                            cx.CursorKind.CONSTRUCTOR):
                        definitions.setdefault(qualified(child), []).append(child)
                    visit(child)
            visit(tu.cursor)
            self.units[filename] = tu, definitions, bad, errors
        return self.units[filename][0]

    def definition(self, filename, name):
        self.translation_unit(filename)
        _, definitions, bad, errors = self.units[filename]
        node = one(definitions.get(name, ()), f'{filename}: {name}')
        if any(node.extent.start.offset <= end and start <= node.extent.end.offset
               for start, end in bad):
            raise ValueError(f'{filename}: {name}: definition intersects an invalid body\n'
                             + '\n'.join(map(str, errors)))
        return node

    def extracted(self, node):
        """The source text of an extracted expression, remembered for its enums."""
        self.expressions.append(node)
        return text(node)


def initializer(node):
    expressions = [c for c in node.get_children() if c.kind.is_expression()]
    if not expressions:
        raise ValueError(f'{node.location}: missing initializer')
    return expressions[-1]  # Earlier expressions are array dimensions.


def arguments(call, sources):
    if call.kind != cx.CursorKind.CALL_EXPR:
        raise ValueError(f'{call.location}: expected constructor call, got {call.kind}')
    return [sources.extracted(arg) for arg in call.get_arguments()]


def constructors(node):
    for child in node.walk_preorder():
        if child.kind == cx.CursorKind.CXX_NEW_EXPR:
            yield one((c for c in child.get_children() if c.kind == cx.CursorKind.CALL_EXPR),
                      f'{child.location}: allocated constructor')


# The fixed recipes the exporter adapts, with their constructor arities.
FIXED = {
    'type_treasure_def': 4, 'type_artifact_def': 2, 'type_black_box_experience_def': 1,
    'type_black_box_gold_def': 1, 'type_black_box_spells_def': 4, 'type_prison_def': 2,
    'type_resource_lump_def': 4, 'type_scholar_def': 0, 'type_shrine_def': 2,
    'type_spell_scroll_def': 2, 'type_witch_hut_def': 0,
}
GROUPS = {
    frozenset(['type_black_box_creature_def']): 'CreatureBoxes',
    frozenset(['type_key_tent_def']): 'KeyTents',
    frozenset(['type_map_dwelling_def']): 'Dwellings',
    frozenset(['type_quest_creature_def', 'type_quest_experience_def', 'type_quest_gold_def']): 'Seers',
}
# Every recipe constructor reaches this one, directly or through another recipe.
TREASURE_BASE = 'type_treasure_def'
SEER_REWARDS = ('type_quest_experience_def', 'type_quest_gold_def')


def validate_group(loop, group):
    if group not in ('KeyTents', 'Seers'):
        return
    body = one((c for c in loop.get_children() if c.kind == cx.CursorKind.COMPOUND_STMT),
               f'{loop.location}: {group} loop body')
    allocations = [(statement, list(constructors(statement))) for statement in body.get_children()]
    allocations = [(statement, calls) for statement, calls in allocations if calls]
    if group == 'Seers':
        first, calls = allocations.pop(0)
        if (first.kind not in (cx.CursorKind.FOR_STMT, cx.CursorKind.WHILE_STMT)
                or len(calls) != 1 or calls[0].spelling != 'type_quest_creature_def'):
            raise ValueError(f'{loop.location}: seer creature loop must precede direct rewards')
    permitted = ('type_key_tent_def',) if group == 'KeyTents' else SEER_REWARDS
    for statement, calls in allocations:
        if (statement.kind not in (cx.CursorKind.UNEXPOSED_EXPR, cx.CursorKind.CALL_EXPR)
                or len(calls) != 1 or calls[0].spelling not in permitted):
            raise ValueError(f'{statement.location}: {group} requires unconditional direct appends')


def statements(body):
    """Walk unconditional lexical scopes without flattening control flow."""
    for statement in body.get_children():
        if statement.kind == cx.CursorKind.COMPOUND_STMT:
            yield from statements(statement)
        else:
            yield statement


def local(node):
    """The function-local variable an expression names, or None."""
    while node.kind == cx.CursorKind.UNEXPOSED_EXPR:
        children = list(node.get_children())
        if len(children) != 1:
            return None
        node = children[0]
    target = node.referenced if node.kind == cx.CursorKind.DECL_REF_EXPR else None
    if target is None or target.kind != cx.CursorKind.VAR_DECL:
        return None
    if target.semantic_parent.kind not in (cx.CursorKind.CXX_METHOD, cx.CursorKind.FUNCTION_DECL):
        return None
    return target


def assigns_local(statement):
    """Whether a statement only stores a loop count (`i = ...;`)."""
    if statement.kind != cx.CursorKind.BINARY_OPERATOR:
        return False
    return local(next(statement.get_children())) is not None


class Bases:
    """Host functions returning each recipe constructor's treasure base.

    Every recipe constructor passes (object type, subtype, value, weight) to
    type_treasure_def, directly or through another recipe. A generated
    function takes the constructor's parameters and returns the arguments
    the constructor passes on, so the host compiler evaluates the C++
    expressions themselves.
    """

    def __init__(self, sources, filename):
        self.sources = sources
        self.filename = filename
        self.emitted = []
        self.done = set()

    def constructor(self, name):
        return self.sources.definition(self.filename, f'{name}::{name}')

    @staticmethod
    def base_call(constructor):
        bases = {child.type.get_declaration().spelling
                 for child in constructor.semantic_parent.get_children()
                 if child.kind == cx.CursorKind.CXX_BASE_SPECIFIER}
        calls = [n for n in constructor.get_children()
                 if n.kind == cx.CursorKind.CALL_EXPR and n.spelling in bases]
        return one(calls, f'{qualified(constructor)}: recipe base initializer')

    @staticmethod
    def parameters(constructor):
        return [p for p in constructor.get_children() if p.kind == cx.CursorKind.PARM_DECL]

    def require(self, name):
        if name in self.done or name == TREASURE_BASE:
            return
        constructor = self.constructor(name)
        call = self.base_call(constructor)
        self.require(call.spelling)
        parameters = ', '.join(self.sources.extracted(p) for p in self.parameters(constructor))
        args = ', '.join(arguments(call, self.sources))
        self.emitted.append(f'// {qualified(constructor)}\n'
                            f'static RecipeBase base_{name}({parameters})\n'
                            f'{{\n    return {self.base(call.spelling, args)};\n}}')
        self.done.add(name)

    def base(self, name, args):
        """The host expression of the treasure base `name(args)` constructs."""
        self.require(name)
        return f'RecipeBase({args})' if name == TREASURE_BASE else f'base_{name}({args})'

    def value_parameters(self, name):
        """The indices of the constructor parameters its treasure value reads."""
        if name == TREASURE_BASE:
            return {2}
        constructor = self.constructor(name)
        parameters = self.parameters(constructor)
        call = self.base_call(constructor)
        used = set()
        for index, arg in enumerate(call.get_arguments()):
            if index in self.value_parameters(call.spelling):
                used |= {parameters.index(n.referenced) for n in arg.walk_preorder()
                         if n.kind == cx.CursorKind.DECL_REF_EXPR and n.referenced in parameters}
        return used

    def value(self, call):
        """The host expression for a grouped recipe's value at its call site.

        The loop counter passed to a grouped recipe is its subtype (tent
        colour, seer prototype). The value must not depend on it; it is
        evaluated with 0 in its place.
        """
        args, counters = [], set()
        for index, arg in enumerate(call.get_arguments()):
            if local(arg) is not None:
                args.append('0')
                counters.add(index)
            else:
                args.append(self.sources.extracted(arg))
        if counters & self.value_parameters(call.spelling):
            raise ValueError(f'{call.location}: {call.spelling} value depends on a loop counter')
        return self.base(call.spelling, ', '.join(args)) + '.m_value'


def recipes(method, bases):
    body = one((c for c in method.get_children() if c.kind == cx.CursorKind.COMPOUND_STMT),
               f'{method.location}: recipe body')
    emitted = []
    groups = []
    for statement in statements(body):
        calls = list(constructors(statement))
        if not calls:
            # Native setup declarations, pool resize/reset and loop counts
            # contain no recipe allocations. Their behavior belongs to Rust.
            setup_calls = [n for n in statement.walk_preorder() if n.kind == cx.CursorKind.CALL_EXPR]
            if any(c.spelling not in ('size', 'resize', 'operator[]') for c in setup_calls):
                raise ValueError(f'{statement.location}: unsupported recipe setup call')
            if (statement.kind not in (cx.CursorKind.DECL_STMT, cx.CursorKind.IF_STMT)
                    and not assigns_local(statement)):
                if len(setup_calls) != 1 or setup_calls[0].spelling != 'resize':
                    raise ValueError(f'{statement.location}: unsupported recipe setup statement')
            continue
        appends = [n for n in statement.walk_preorder()
                   if n.kind == cx.CursorKind.CALL_EXPR and n.spelling == 'push_back'
                   and any(c.kind == cx.CursorKind.MEMBER_REF_EXPR and c.spelling == 'm_objectGenerators'
                           for c in n.walk_preorder())]
        if len(appends) != len(calls):
            raise ValueError(f'{statement.location}: recipes must be appended to m_objectGenerators')
        if statement.kind in (cx.CursorKind.FOR_STMT, cx.CursorKind.WHILE_STMT):
            kinds = frozenset(c.spelling for c in calls)
            group = GROUPS.get(kinds)
            if group is None:
                raise ValueError(f'{statement.location}: unsupported dynamic recipe group {sorted(kinds)}')
            if group in ('CreatureBoxes', 'Dwellings') and len(calls) != 1:
                raise ValueError(f'{statement.location}: repeated allocation in {group}')
            if group == 'Seers' and sum(c.spelling == 'type_quest_creature_def' for c in calls) != 1:
                raise ValueError(f'{statement.location}: repeated seer creature allocation')
            validate_group(statement, group)
            groups.append(group)
            emitted.append(f'std::printf("TreasureRecipe::{group},");')
            continue
        if statement.kind not in (cx.CursorKind.UNEXPOSED_EXPR, cx.CursorKind.CALL_EXPR):
            raise ValueError(f'{statement.location}: conditional or unsupported fixed recipe')
        call = one(calls, f'{statement.location}: fixed recipe')
        args = arguments(call, bases.sources)
        if FIXED.get(call.spelling) != len(args):
            raise ValueError(f'{call.location}: unsupported recipe {call.spelling}/{len(args)}')
        emitted.append(f'emit_{call.spelling}({", ".join([bases.base(call.spelling, ", ".join(args)), *args])});')
    if sorted(groups) != sorted(GROUPS.values()):
        raise ValueError(f'{method.location}: missing or repeated dynamic recipe groups: {groups}')
    return '\n'.join(emitted)


def tent_values(method, bases):
    calls = [c for c in constructors(method) if c.spelling == 'type_key_tent_def']
    if not calls:
        raise ValueError(f'{method.location}: missing tent recipes')
    for call in calls:
        if len(list(call.get_arguments())) != 2:
            raise ValueError(f'{call.location}: unsupported tent constructor')
    return '{' + ', '.join(bases.value(call) for call in calls) + '}'


def seer_rewards(method, bases):
    emitted = []
    for call in constructors(method):
        if call.spelling not in SEER_REWARDS:
            continue
        args = list(call.get_arguments())
        if len(args) != 2:
            raise ValueError(f'{call.location}: unsupported seer constructor')
        kind = call.spelling.removeprefix('type_quest_').removesuffix('_def').capitalize()
        emitted.append(f'RMG_SEER_REWARD({kind}, {bases.value(call)}, '
                       f'{bases.sources.extracted(args[0])})')
    if not emitted:
        raise ValueError(f'{method.location}: missing seer rewards')
    return '\n'.join(emitted)


def expand(template, sources):
    """Expand the template's directives.

    `// @rmg bases FILE` stands where the recipe base functions the other
    directives of FILE need are written; it is filled in last.
    """
    output = []
    bases = {}
    for line in template.splitlines(keepends=True):
        match = re.fullmatch(
            r'// @rmg (initializer|arguments|recipes|tent_values|seer_rewards|bases) (\S+)(?: (\S+))?\n?',
            line)
        if match is None:
            output.append(line)
            continue
        operation, filename, name = match.groups()
        recipe_bases = bases.setdefault(filename, Bases(sources, filename))
        newline = '\n' if line.endswith('\n') else ''
        if operation == 'bases':
            output.append((recipe_bases, newline))
            continue
        node = sources.definition(filename, name)
        if operation == 'initializer':
            if output and isinstance(output[-1], str) and '[@count]' in output[-1]:
                count = node.type.get_array_size()
                if count <= 0:
                    raise ValueError(f'{node.location}: expected a bounded array')
                output[-1] = output[-1].replace('[@count]', f'[{count}]')
            value = sources.extracted(initializer(node))
        elif operation == 'arguments':
            value = ', '.join(arguments(initializer(node), sources))
        else:
            value = {'recipes': recipes, 'tent_values': tent_values,
                     'seer_rewards': seer_rewards}[operation](node, recipe_bases)
        output.append(value + newline)
    return ''.join(part if isinstance(part, str) else '\n\n'.join(part[0].emitted) + part[1]
                   for part in output)


def main():
    template, output = map(Path, sys.argv[1:])
    from game_profile import Profiles
    profiles = Profiles(ROOT, output.parent / 'msvc-include')
    sources = Sources(ROOT, profiles)
    generated = expand(template.read_text(), sources)
    if '// @rmg ' in generated or '[@count]' in generated:
        raise ValueError('unrecognized extraction directive')
    from declarations import generate as declarations
    from constants import generate as constants
    header = declarations(sources) + constants(sources)
    output.with_name('declarations.h').write_text(header)
    output.write_text(generated)
    here = Path(__file__).resolve().parent
    sources.dependencies.add(profiles.project.root / profiles.project.path)
    sources.dependencies.update(here / name for name in ('game_profile.py', 'declarations.py', 'constants.py'))
    for path in sorted(sources.dependencies):
        print(f'cargo:rerun-if-changed={path}')


if __name__ == '__main__':
    main()
