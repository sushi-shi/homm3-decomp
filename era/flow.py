"""Find out what the numbers of the rules are.

Every number of a rule comes from somewhere and goes somewhere: a member of a
handle gives it, a function passes it on, a table keeps it, a comparison meets
it with another one. This follows them through all modules at once and
connects each written number with what the interface says about its place.

    hero:openBook(id, true, 16)               the argument is a spell
    [24] = {skills = ..., spell = 16}         so is the field that ends there
    if standing.path == 9                     a rule's own `type Path = number`

A `Cell` is a place that holds a number. `after` leads to the places that get
the same number, `before` to those that it comes from, and `same` to those it
is compared with or counts as.
"""
from dataclasses import dataclass, field

import domains
import luau
import schema
import world
from domains import By, Domain, Pairs

# A number that measures something, by the word of the interface.
MEASURE = Domain("number", "An amount.", measure=True)
# The same, but only a calculation says so.
CALCULATED = Domain("calculated", "Something to calculate with.", measure=True)
# What a roll gives, unless it goes where a name is due.
DRAWN = Domain("drawn", "The result of a roll.", measure=True)
BITS = Domain("bits", "Several yes or no in one number.", measure=True)
AMOUNTS = (MEASURE, BITS, DRAWN, CALCULATED)
# What a domain calls the number that is no name of a thing.
NOTHING = ("none", "nothing", "invalid", "no", "neutral")


class Cell:
    __slots__ = ("known", "before", "after", "same", "saved")

    def __init__(self, known=None):
        self.known, self.before, self.after, self.same = known, [], [], []
        self.saved = False                           # it is kept with the game, and zero at first

    def to(self, other):
        if other is not self:
            self.after.append(other)
            other.before.append(self)

    def like(self, other):
        if other is not self:
            self.same.append(other)
            other.same.append(self)

    def reach(self, forwards):
        """The domains on the way to where the number goes, or comes from."""
        seen, todo, found = {id(self)}, [self], []
        while todo:
            cell = todo.pop()
            if cell.known is not None:
                if cell.known not in found:
                    found.append(cell.known)
                # What the interface has named is not renamed by what lies behind.
                if cell is not self:
                    continue
            for other in (cell.after if forwards else cell.before) + cell.same:
                if id(other) not in seen:
                    seen.add(id(other))
                    todo.append(other)
        return found


@dataclass(eq=False)
class Site:
    """A number that is written in a rule."""
    module: str
    at: int
    end: int
    value: object
    how: str = ""                                    # what the rule does with it
    place: str = ""                                  # and where: "answer" of a function or of a choice, a "roll",
                                                     # "filler" of a list or a record without content, "head" of a
                                                     # list that counts from 0, "count" 1, 2, 3 or a "named" list
    cells: list = field(default_factory=list)
    beside: list = field(default_factory=list)       # the other side of a calculation
    mates: list = field(default_factory=list)        # what stands in the same call or table
    name: str = ""                                   # what a definition calls it
    scope: object = None
    doubt: bool = False                              # an amount goes to the same place

    def found(self):
        """The domains of its place. First what the number goes to counts, then
        what else goes there. Without a name an amount counts, then a guess."""
        weak = []
        for forwards in (True, False):
            out = []
            for cell in self.cells:
                out.extend(k for k in cell.reach(forwards) if k not in out)
            names = [k for k in out if k not in AMOUNTS]
            self.doubt = MEASURE in out and bool(names)
            sure = [k for k in names if isinstance(k, Domain)]
            if sure and self.value == 0 and self.kept():
                # Zero is what nobody has written, whatever the domain calls it.
                sure = [k if any(call in NOTHING for call in k.called(0)) else domains.SAVED for k in sure[:1]]
            if sure:
                return sure
            if names:
                return self.settled(names)
            if MEASURE in out:
                return [MEASURE]
            weak.extend(out)
        # What else goes where this one goes: the other side of `x or -1`.
        beside = [k for cell in self.cells for one in cell.after for k in one.reach(False)]
        names = {k: None for k in beside if isinstance(k, Domain) and k not in AMOUNTS}
        if names:
            self.doubt = True
            return list(names)
        return next(([k] for k in AMOUNTS if k in weak or k in beside), [])

    def kept(self):
        """Whether it goes to a number that is saved with the game, or meets one
        that comes from there."""
        near = [c for cell in self.cells for c in cell.after + cell.same]
        if any(c.saved for one in near for c in (one, *one.after)):
            return True
        for _ in range(4):
            near = [c for one in near if one.known is None for c in one.before]
            if any(c.saved for c in near):
                return True
        return False

    def settled(self, names):
        """A subject beside a specialty that is written out, or the like."""
        out = []
        for by in names:
            calls = [c for c in (mate.called(by.of) for mate in self.mates) if c] if by.of else []
            known = by.domain(calls[0]) if len(set(calls)) == 1 else by
            if known not in out:
                out.append(known or MEASURE)
        return out


# ------------------------------------------------------------ kinds of values

class Value:
    """Anything that is not a number, a table, a function or a handle."""
    def __init__(self, text=None):
        self.text = text                             # of a string that is written out


class Unknown:
    """Something whose shape is not known yet. It becomes what it meets."""
    def __init__(self):
        self.now = None


class Number:
    def __init__(self, cell=None, value=None, call=None):
        self.cell = cell or Cell()
        self.value, self.call = value, call          # of a constant, and its name
        self.site = None                             # where it is written
        self.constant = False                        # it never gets another value

    def called(self, kind):
        """The name of a constant in a domain, if it has one there."""
        if self.call in kind.names:
            return self.call
        if self.value is not None and any(kind in self.cell.reach(forwards) for forwards in (True, False)):
            return next(iter(kind.called(self.value)), None)
        return None


class Table:
    def __init__(self, fields=None, key=None, item=None, module=None):
        self.fields, self.key, self.item = fields or {}, key, item
        self.listed = []                             # the values that a constructor lists
        self.made = []                               # the tables that get where this one is
        self.module = module                         # whose exports these are
        self.declared = False                        # by a type, and not made
        self.fixed = False                           # a constructor with a name, whose numbers are constants
        self.names = None                            # the domain whose names these are
        self.event = None                            # the record of a hook, and
        self.source = None                           # that of the hook itself for a result


class Saved(Table):
    """A saved field. Two of them in one list have nothing to do with each other."""


class Handle:
    def __init__(self, entity):
        self.entity = entity


class Function:
    def __init__(self, params, results, node=None, scope=None, file=None, generics=()):
        self.params, self.results = params, results
        self.node, self.scope, self.file, self.generics = node, scope, file, generics
        self.builtin = None


def shape(value):
    while isinstance(value, Unknown):
        if value.now is None:
            return value
        value = value.now
    return value


def like(value):
    """A place of its own for values such as this one, apart from it."""
    if isinstance(value, Number):
        return Number()
    if isinstance(value, Saved):
        return Reader.state(None, "hero", [])
    if type(value) is Table and value.module is None and value.names is None and value.event is None:
        return Table()
    return value


def flow(source, target, seen=None):
    """`source` gets where `target` is."""
    source, target = shape(source), shape(target)
    if source is target:
        return
    # A number gets a place of its own, for others can come there later.
    if isinstance(target, Unknown):
        target.now = source
        if isinstance(source, Number):
            target.now = Number(value=source.value, call=source.call)
            source.cell.to(target.now.cell)
        return
    if isinstance(source, Unknown):
        source.now = target
        if isinstance(target, Number):
            source.now = Number()
            source.now.cell.to(target.cell)
        return
    if isinstance(source, Number) and isinstance(target, Number):
        source.cell.to(target.cell)
        return
    seen = seen if seen is not None else set()
    if (id(source), id(target)) in seen:
        return
    seen.add((id(source), id(target)))
    if isinstance(source, Saved) and isinstance(target, Saved):
        # Two fields in one list differ. A declared type tells what a field holds.
        left, right = (one.fields["get"].results[0].cell for one in (source, target))
        left.known = left.known or right.known
        return
    if isinstance(source, Table) and isinstance(target, Table):
        for name, value in list(target.fields.items()):
            if name in source.fields:
                flow(source.fields[name], value, seen)
            elif source.item is not None:
                flow(source.item, value, seen)
        for name, value in list(source.fields.items()):
            if name not in target.fields:
                if target.item is not None:
                    flow(value, target.item, seen)
                else:
                    target.fields[name] = made = like(shape(value))
                    flow(value, made, seen)
        for part in ("key", "item"):
            left, right = getattr(source, part), getattr(target, part)
            if left is None:
                setattr(source, part, right)
            elif right is None:
                setattr(target, part, left)
            else:
                flow(left, right, seen)
                flow(right, left, seen)
        target.made.append(source)
    elif isinstance(source, Function) and isinstance(target, Function):
        if target.node is None and not target.builtin:
            for part in ("node", "scope", "file", "generics", "builtin"):
                setattr(target, part, getattr(source, part))
        for mine, wanted in zip(source.params, target.params):
            flow(wanted, mine, seen)
        for mine, wanted in zip(source.results, target.results):
            flow(mine, wanted, seen)


COUPLES = []


class Couples(Table):
    """What `domains.Pairs` describes: a list of a kind, a number, a kind ..."""
    def __init__(self, pairs):
        super().__init__(key=Number(Cell(MEASURE)), item=Number())
        self.pairs = pairs
        COUPLES.append(self)

    def settle(self):
        """Once all is read, look at every list that can get here."""
        seen, todo = {id(self)}, list(self.made)
        while todo:
            table = todo.pop()
            if id(table) not in seen:
                seen.add(id(table))
                self.take(table)
                todo.extend(table.made)

    def take(self, table):
        for i, one in enumerate(table.listed):
            one = shape(one)
            if not isinstance(one, Number):
                continue
            wanted = self.pairs.second if i % 2 else self.pairs.first
            if isinstance(wanted, By):
                before = shape(table.listed[i - 1])
                call = before.call if isinstance(before, Number) else None
                if call is None and isinstance(before, Number) and before.value is not None:
                    call = next(iter(self.pairs.first.called(before.value)), None)
                wanted = wanted if call is None else wanted.domain(call)
            one.cell.to(Cell(wanted or MEASURE))


def interface(kind, by=None):
    """A value of a type of era/world.py. `by` answers for a `By`."""
    if kind is None or kind in (world.BOOL, world.TEXT):
        return Value()
    if kind == world.INT:
        return Number(Cell(MEASURE))
    if isinstance(kind, By):
        return Number(Cell((by and by(kind)) or kind))
    if isinstance(kind, Domain):
        return Number(Cell(kind))
    if isinstance(kind, Pairs):
        return Couples(kind)
    if isinstance(kind, world.Ref):
        return Handle(kind.entity)
    if isinstance(kind, world.List):
        return Table(key=Number(Cell(MEASURE)), item=interface(kind.item, by))
    raise TypeError(kind)


def part_of(part):
    """`C.spells.strike`, or a relation such as `C.creatures.eighthOf`."""
    if isinstance(part, domains.Part):
        return Function([Number(Cell(part.domain))], [Value()])
    return Function([Number(Cell(kind or MEASURE)) for kind, _ in part.given.values()], [Number(Cell(part.of))])


MEMBERS = {}
for _member in world.members:
    if _member.kind != "set":
        MEMBERS[_member.entity, _member.name] = _member


def record(name, by=None):
    """A record of era/schema.py."""
    return Table({key: _record_field(kind, by) for key, kind in schema.records[name].items()})


def _record_field(kind, by):
    if isinstance(kind, schema.Array):
        return Table(key=Number(Cell(MEASURE)), item=_record_field(kind.item, by))
    if isinstance(kind, schema.Range):
        known = kind.kind or MEASURE
        if isinstance(known, By):
            known = (by and by(known)) or known
        return Number(Cell(known))
    if isinstance(kind, schema.Ref):
        return Handle(kind.entity)
    if isinstance(kind, str):
        return record(kind, by)
    return Value()


# ---------------------------------------------------------------- the modules

@dataclass
class Module:
    name: str
    source: str
    body: list
    parser: object
    exports: object = None
    types: dict = field(default_factory=dict)        # the aliases
    known: dict = field(default_factory=dict)        # the shapes of those without parameters
    domains: dict = field(default_factory=dict)      # `type Path = number`
    imports: dict = field(default_factory=dict)      # the modules by their local name
    scope: dict = field(default_factory=dict)        # the locals of the file
    changed: set = field(default_factory=set)        # names and fields that are assigned
    members: dict = field(default_factory=dict)      # the functions that it exports, by their local names

    def line(self, at):
        return self.source.count("\n", 0, at) + 1


BUILTIN = {"ipairs", "pairs", "assert", "tostring", "tonumber", "select", "type", "typeof", "error", "next", "unpack", "print"}
LIBRARIES = {"table", "math", "string", "bit32", "os", "coroutine", "utf8", "buffer", "vector"}
# A short function is looked at anew for every call, so that the numbers of
# one caller do not mix with those of another.
SHORT = 90


def _size(node):
    if isinstance(node, luau.Node):
        return 1 + sum(_size(part) for name, part in node.__dict__.items() if name not in ("kind", "at"))
    if isinstance(node, (list, tuple)):
        return sum(map(_size, node))
    return 0


def plain_number(node):
    """What a written number says, a cast one as well."""
    while node.kind in ("group", "cast"):
        node = node.of
    if node.kind == "unary" and node.sign == "-":
        inside = plain_number(node.of)
        return None if inside is None else -inside
    return node.value if node.kind == "number" else None


def blank(node):
    """Whether a record or a list has nothing in it yet: 0, -1, false, "" and
    tables of these."""
    if node.kind == "table":
        return all(blank(one.value) for one in node.fields)
    return plain_number(node) in (0, -1) or node.kind == "nil" or node.kind in ("text", "flag") and not node.value


def assigned(node, found):
    """The names and fields that something is assigned to."""
    if isinstance(node, list):
        for one in node:
            assigned(one, found)
    elif isinstance(node, luau.Node):
        for target in node.targets if node.kind == "assign" else [node.target] if node.kind == "compound" else []:
            if target.kind in ("name", "field"):
                found.add(target.name)
        for part in node.__dict__.values():
            if isinstance(part, (list, luau.Node)):
                assigned(part, found)


class Reader:
    """Reads all modules. `sources` holds their text by `scope/area/name`, and
    `bindings` the conditions under which hooks call a function that a module
    exports, a table for each subscription."""

    def __init__(self, sources, bindings=None):
        self.sources, self.bindings = sources, bindings or {}
        self.modules, self.sites, self.saved = {}, {}, {}
        self.facts, self.depth, self.trees = [], 0, {}
        self.tables = {}                             # those of the catalog
        self.uses = {}                               # of a name, by its place
        self.shapes = {}                             # the last value of each expression
        self.owner = {}                              # the module of a statement
        self.constants = {}                          # what a name or field always is, by its node
        self.making = {}                             # generic types that name themselves

    def read(self):
        COUPLES.clear()
        for name in self.sources:
            self.module(name)
        for one in list(COUPLES):
            one.settle()
        return self

    # --------------------------------------------------------- modules

    def module(self, name):
        if name in self.modules:
            return self.modules[name]
        source = self.sources[name]
        body, parser = luau.parse(source)
        self.modules[name] = file = Module(name, source, body, parser)
        for one in body:
            if one.kind == "alias":
                file.types[one.name] = one
                if one.type.kind == "typeName" and one.type.name == "number" and not one.type.module:
                    file.domains[one.name] = Domain(one.name, "", origin=name)
        assigned(body, file.changed)
        if body and body[-1].kind == "return" and body[-1].values:
            made = body[-1].values[0]
            while made.kind == "call" and made.args:
                made = made.args[0]
            if made.kind == "table":
                file.members = {one.name: one.value.name for one in made.fields
                                if one.kind == "named" and one.value.kind == "name"}
        scope = Scope(None, file, file.scope)
        result = Unknown()
        self.block(body, scope, [result])
        file.exports = shape(result)
        for kind in file.domains.values():
            self.names(file, kind)
        return file

    def names(self, file, kind):
        """The table of names that stands beside `type Path = number`."""
        call = kind.name[0].lower() + kind.name[1:]
        table = shape(file.scope.get(call, Value()))
        if isinstance(table, Table):
            kind.names = {name: shape(v).value for name, v in table.fields.items()
                          if isinstance(shape(v), Number) and shape(v).value is not None}
            kind.ends = {"first", "last", "count"} & set(kind.names)

    def path(self, name, file):
        """What an import means: a module, or the word for one of the SDK."""
        found = self.require(name, file)
        return found.module if isinstance(found, Table) and isinstance(found.module, (str, Module)) else Unknown()

    def require(self, name, file):
        folder = file.name.split("/")
        if name.startswith("./"):
            path = "/".join([*folder[:-1], name[2:]])
        else:
            path = "/".join([*folder[:-2], name[3:]])
        last = path.rsplit("/", 1)[-1]
        if path not in self.sources and f"api/{last}" in self.sources:
            path = f"api/{last}"
        if path == "api/state":
            return Table(module="state")
        if path in self.sources and path != "api/game":
            found = self.module(path)
            exports = found.exports
            if isinstance(exports, Table):
                exports.module = found
            return exports or Unknown()
        return Table(module=last)

    # ----------------------------------------------------------- types

    def type(self, node, scope, by=None):
        """A value of a declared type."""
        kind = node.kind
        if kind == "optional":
            return self.type(node.of, scope, by)
        if kind == "typeName":
            return self.named(node, scope, by)
        if kind == "tableType":
            item = self.type(node.item, scope) if node.item is not None else None
            key = None
            if node.key is not None:
                key = self.type(node.key, scope)
            elif item is not None:
                key = Number(Cell(MEASURE))
            made = Table({name: self.type(t, scope) for name, t in node.fields.items()}, key, item)
            made.declared = True
            return made
        if kind == "functionType":
            inner = scope.child({f"<{g}>": Unknown() for g in node.generics})
            return Function([self.type(t, inner) for t in node.params], [self.type(t, inner) for t in node.result])
        if kind == "union":
            for option in node.options:
                if option.kind != "literal":
                    return self.type(option, scope, by)
            return Value()
        if kind == "typeof":
            return self.value(node.of, scope)
        return Value()

    def named(self, node, scope, by=None):
        name, file = node.name, scope.file
        if node.module:
            file = scope.file.imports.get(node.module)
            if file == "world":
                return Handle(name) if name in world.entities else Table(module="world")
            if file == "catalog":
                return Number(Cell(domains.domains[name])) if name in domains.domains else Number()
            if file == "events":
                made = record(name, by)
                made.event = name
                return made
            if file == "game" and name == "Value":
                return Table({part: Number(Cell(MEASURE)) for part in ("base", "rank", "level", "quantity")})
            if file == "state" and name in ("Global", "Saved"):
                kinds = [shape(self.type(a, scope)) for a in node.args[0 if name == "Global" else 1:]]
                known = next((k.cell.known for k in kinds if isinstance(k, Number)), None)
                owner = None if name == "Global" or not node.args else self.type(node.args[0], scope)
                return self.state("game" if name == "Global" else "hero", [], known, owner)
            if file == "state":
                return Value()
            if not isinstance(file, Module):
                return Unknown()
            scope = Scope(None, file, {})
        generic = scope.find(f"<{name}>")
        if generic is not None:
            return generic
        if name == "number":
            return Number()
        if name in ("string", "boolean", "nil"):
            return Value()
        if name in file.domains:
            return Number(Cell(file.domains[name]))
        alias = file.types.get(name)
        if alias is None:
            return Unknown()
        if (file.name, name) in self.making:
            return self.making[file.name, name]
        if alias.generics:
            given = [self.type(a, scope) for a in node.args]
            inner = scope.child({f"<{g}>": (given[i] if i < len(given) else Unknown()) for i, g in enumerate(alias.generics)})
            self.making[file.name, name] = made = Unknown()
            made.now = self.type(alias.type, inner)
            del self.making[file.name, name]
            return made
        if name not in file.known:
            file.known[name] = made = Unknown()
            made.now = self.type(alias.type, Scope(None, file, {}))
            if isinstance(shape(made), (Saved, Number)):
                del file.known[name]
                return shape(made)
        return file.known[name]

    # ------------------------------------------------------ statements

    def block(self, body, scope, results):
        for one in body:
            self.owner[one] = scope.file
            getattr(self, "on_" + one.kind)(one, scope, results)

    def inside(self, body, scope, results, facts=()):
        self.facts.append(dict(facts))
        self.block(body, scope.child(), results)
        self.facts.pop()

    def on_alias(self, one, scope, results):
        pass

    on_break = on_continue = on_alias

    def on_do(self, one, scope, results):
        self.inside(one.body, scope, results)

    def on_while(self, one, scope, results):
        self.value(one.test, scope)
        self.inside(one.body, scope, results)

    def on_repeat(self, one, scope, results):
        inner = scope.child()
        self.block(one.body, inner, results)
        self.value(one.test, inner)

    def on_if(self, one, scope, results):
        self.value(one.test, scope)
        self.inside(one.body, scope, results, self.learned(one.test, scope))
        if one.other is not None:
            self.inside(one.other, scope, results)

    def on_count(self, one, scope, results):
        name = Number(shape(self.type(one.name.type, scope)).cell if one.name.type is not None else None)
        for part, how in ((one.first, "first"), (one.last, "last")):
            value = shape(self.value(part, scope, "loop " + how))
            if isinstance(value, Number):
                value.cell.to(name.cell)
        if one.step is not None:
            step = shape(self.value(one.step, scope, "step"))
            if isinstance(step, Number):
                step.cell.to(Cell(MEASURE))
        self.inside_with({one.name.name: name}, one.body, scope, results)

    def inside_with(self, names, body, scope, results):
        self.facts.append({})
        self.block(body, scope.child(names), results)
        self.facts.pop()

    def on_each(self, one, scope, results):
        values = [shape(self.value(v, scope)) for v in one.values]
        table, names = values[0], {}
        parts = [Unknown(), Unknown()]
        if isinstance(table, Walk):
            table = shape(table.table)
        if isinstance(table, Table):
            if table.item is None and table.fields:
                self.anywhere(table)
            table.item = table.item if table.item is not None else Unknown()
            table.key = table.key if table.key is not None else Unknown()
            parts = [table.key, table.item]
        for binding, part in zip(one.names, parts):
            if binding.type is not None:
                wanted = self.type(binding.type, scope)
                flow(part, wanted)
                part = wanted
            names[binding.name] = part
        for binding in one.names[2:]:
            names[binding.name] = Unknown()
        self.inside_with(names, one.body, scope, results)

    def on_function(self, one, scope, results):
        made = self.value(one.value, scope)
        flow(made, self.value(one.target, scope))

    def on_localFunction(self, one, scope, results):
        scope.names[one.target.name] = holder = Unknown()
        holder.now = self.lambda_(one.value, scope, one.target.name)

    def on_local(self, one, scope, results):
        for binding, node in zip(one.names, one.values):
            while node.kind in ("field", "cast"):
                node = node.of
            if node.kind == "call" and node.of.kind == "name" and node.of.name == "require" and node is one.values[0]:
                scope.file.imports[binding.name] = self.path(node.args[0].value, scope.file)
        values = self.many(one.values, scope, len(one.names), [b.name for b in one.names])
        for i, binding in enumerate(one.names):
            value = values[i] if i < len(values) else Unknown()
            if binding.type is not None:
                wanted = self.type(binding.type, scope)
                flow(value, wanted)
                value, given = wanted, shape(value)
                if (isinstance(given, (Function, Handle)) or isinstance(given, Table) and given.fixed
                        or isinstance(shape(wanted), (Unknown, Value))):
                    value = given
                elif isinstance(shape(value), Number) and isinstance(given, Number):
                    shape(value).value, shape(value).call = given.value, given.call
            if isinstance(binding.type, luau.Node) or not isinstance(shape(value), Number):
                scope.names[binding.name] = value
            else:
                # A local of its own, for it can get other numbers later.
                given = shape(value)
                holder = Number(value=given.value, call=given.call)
                holder.constant = binding.name not in scope.file.changed and (
                    given.constant or given.site is not None and given.value is not None)
                if holder.constant and given.site is not None and i < len(one.values) and (
                        one.values[i].kind in ("number", "unary")):
                    given.site.how = "constant"
                given.cell.to(holder.cell)
                scope.names[binding.name] = holder
            scope.begins[binding.name] = binding.at

    def on_assign(self, one, scope, results):
        values = self.many(one.values, scope, len(one.targets))
        for target, value in zip(one.targets, values):
            place = shape(self.value(target, scope, "place"))
            if isinstance(place, Number):
                place.value = place.call = None
            flow(value, place)

    def on_compound(self, one, scope, results):
        place = shape(self.value(one.target, scope, "place"))
        value = shape(self.value(one.value, scope, "calculated"))
        if isinstance(place, Number):
            place.value = place.call = None
        if one.sign != "..":
            for number in (value,):
                if isinstance(number, Number):
                    self.calculated(one.value, number, place, scope)

    def on_return(self, one, scope, results):
        for value, result in zip(self.many(one.values, scope, len(results)), results):
            flow(value, result)
        self.stands(one.values, scope, "answer")

    def on_perform(self, one, scope, results):
        self.value(one.call, scope)

    # ----------------------------------------------------- expressions

    def many(self, nodes, scope, wanted, names=()):
        """The values of a list. A call at the end can give several."""
        out = []
        for i, node in enumerate(nodes):
            call = names[i] if i < len(names) else ""
            if i == len(nodes) - 1 and node.kind == "call" and wanted > len(nodes):
                out.extend(self.call(node, scope))
            else:
                out.append(self.value(node, scope, "named" if call else "", call))
        return out

    def value(self, node, scope, how="", call=""):
        made = self.reckon(node, scope, how, call)
        self.shapes[node] = made
        if node.kind in ("name", "field") and how != "place":
            given = shape(made)
            value = given.value if isinstance(given, Number) and given.constant else None
            if self.constants.setdefault(node, value) != value:
                self.constants[node] = None
        return made

    def reckon(self, node, scope, how, call):
        kind = node.kind
        if kind == "number":
            return self.written(node, node.value, node.at, scope, how, call)
        if kind == "name":
            found = scope.find(node.name)
            if found is None:
                if node.name in LIBRARIES or node.name in BUILTIN:
                    found = Function([], [])
                    found.builtin = node.name
                else:
                    found = Unknown()
            return found
        if kind == "group":
            return self.value(node.of, scope, how, call)
        if kind == "text":
            return Value(node.value)
        if kind == "field":
            return self.field(node, scope)
        if kind == "index":
            return self.index(node, scope)
        if kind == "call":
            values = self.call(node, scope)
            return values[0] if values else Value()
        if kind == "table":
            return self.table(node, scope, how if how in ("named", "frozen") else "")
        if kind == "lambda":
            return self.lambda_(node, scope)
        if kind == "cast":
            given = self.value(node.of, scope, how, call)
            wanted = shape(self.type(node.type, scope))
            if isinstance(wanted, (Unknown, Value)):
                return given
            flow(given, wanted)
            return wanted
        if kind == "choice":
            self.value(node.test, scope)
            self.facts.append(self.learned(node.test, scope))
            then = self.value(node.then, scope, how, call)
            self.facts.pop()
            other = self.value(node.other, scope, how, call)
            self.stands([node.then, node.other], scope, "answer")
            return self.either([then, other])
        if kind == "unary":
            return self.unary(node, scope, how, call)
        if kind == "binary":
            return self.binary(node, scope, how, call)
        if kind == "template":
            for part in node.parts:
                self.value(part, scope)
        return Value()

    def stands(self, nodes, scope, place):
        """Tells the numbers among some expressions where they stand."""
        for node in nodes:
            while node.kind in ("group", "cast"):
                node = node.of
            site = self.sites.get((scope.file.name, node.at)) if node.kind in ("number", "unary") else None
            if site is not None:
                site.place = place

    def written(self, node, value, at, scope, how, call=""):
        key = scope.file.name, at
        site = self.sites.get(key)
        if site is None:
            token = next(t for t in scope.file.parser.tokens[self.token(scope.file, node.at):] if t[2] == node.at)
            self.sites[key] = site = Site(scope.file.name, at, node.at + len(token[1]), value, how, name=call)
        cell = Cell()
        site.cells.append(cell)
        site.scope = scope
        made = Number(cell, value)
        made.site = site
        return made

    def token(self, file, at):
        low, high = 0, len(file.parser.tokens)
        while low < high:
            middle = (low + high) // 2
            if file.parser.tokens[middle][2] < at:
                low = middle + 1
            else:
                high = middle
        return low

    def either(self, values):
        """One of several values."""
        values = [v for v in map(shape, values) if not isinstance(v, Value) or v.text]
        numbers = [v for v in values if isinstance(v, Number)]
        if numbers:
            made = Number()
            for one in numbers:
                one.cell.to(made.cell)
            return made
        first = next((v for v in values if not isinstance(v, (Unknown, Value))), None)
        if first is None:
            return values[0] if values else Value()
        for one in values:
            if one is not first and not isinstance(one, Unknown):
                flow(one, first)
        return first

    def field(self, node, scope):
        of = shape(self.value(node.of, scope))
        name = node.name
        if isinstance(of, Function) and of.builtin in LIBRARIES:
            made = Function([], [])
            made.builtin = f"{of.builtin}.{name}"
            if name in ("huge", "pi"):
                return Number(Cell(MEASURE))
            return made
        if isinstance(of, Handle):
            member = MEMBERS.get((of.entity, name))
            if member is None:
                return Unknown()
            if member.kind == "get":
                made = interface(member.result, lambda by: self.chosen(by, node.of, scope))
                return made
            made = Function([], [])
            made.builtin = member
            return made
        if isinstance(of, Table):
            if of.module == "catalog":
                kind = next((d for d in domains.domains.values() if d.table == name), None)
                if kind is None:
                    whole = next((d for d in domains.domains.values() if d.parts and d.plural == name), None)
                    return Table({call: part_of(part) for call, part in whole.parts.items()}) if whole else Unknown()
                if kind.name in self.tables:
                    return self.tables[kind.name]
                self.tables[kind.name] = made = Table(
                    {n: Number(Cell(kind), v, n) for n, v in kind.names.items()}, Number(), Number(Cell(kind)))
                for one in made.fields.values():
                    one.constant = True
                made.names = kind
                return made
            if of.module == "world":
                return Handle({"game": "Game", "ui": "UI"}.get(name, name))
            if of.module in ("state", "game"):
                made = Function([], [])
                made.builtin = f"{of.module}.{name}"
                return made
            if of.event and name in schema.records[of.event]:
                kind = schema.records[of.event][name]
                if isinstance(kind, schema.Range) and isinstance(kind.kind, By):
                    return Number(Cell(self.chosen(kind.kind, node.of, scope, of) or kind.kind))
            if of.names is not None:
                self.uses[scope.file.name, node.at] = of.names, name
            if name not in of.fields:
                if of.item is not None:
                    return of.item
                of.fields[name] = Unknown()
            return of.fields[name]
        if isinstance(of, Unknown):
            of.now = Table({name: Unknown()})
            return of.now.fields[name]
        return Unknown()

    def index(self, node, scope):
        of, key = shape(self.value(node.of, scope)), shape(self.value(node.key, scope, "index"))
        if isinstance(of, Unknown):
            of.now = of = Table()
        if not isinstance(of, Table):
            return Unknown()
        if isinstance(key, Value) and key.text is not None:
            if key.text not in of.fields:
                of.fields[key.text] = of.item if of.item is not None else Unknown()
            return of.fields[key.text]
        if of.item is None and of.fields and isinstance(key, Value):
            self.anywhere(of)
        if of.item is None:
            of.item = Unknown()
        # The first and the second of a pair can mean different things.
        keyed = shape(of.key).cell.known if isinstance(shape(of.key), Number) else None
        if isinstance(key, Number) and isinstance(key.value, int) and isinstance(shape(of.item), Number) and (
                keyed in (None, MEASURE) and shape(of.item).cell.known is None):
            place = f"#{key.value}"
            if place not in of.fields:
                of.fields[place] = made = Number()
                if not of.declared:
                    flow(of.item, made)
            key.cell.to(Cell(MEASURE))
            return of.fields[place]
        if isinstance(key, Number):
            if of.key is None or isinstance(shape(of.key), Unknown):
                of.key = Number()
            if isinstance(shape(of.key), Number):
                shape(of.key).cell.like(key.cell)
        return of.item

    @staticmethod
    def anywhere(table):
        """Any field of a table, for a key that is worked out."""
        values = [shape(v) for v in table.fields.values()]
        if values and all(isinstance(v, Number) for v in values):
            table.item = Number()
            for value in values:
                value.cell.like(table.item.cell)
        else:
            table.item = next((v for v in values if not isinstance(v, Value)), Unknown())
            for value in values:
                if value is not table.item and isinstance(value, Table):
                    flow(value, table.item)

    def table(self, node, scope, fixed=""):
        """A constructor. The numbers of one that a local is called after, or
        that is frozen, are names of these numbers."""
        made = Table()
        made.fixed = bool(fixed)
        for one in node.fields:
            if one.kind == "named":
                how = fixed if fixed and one.value.kind in ("table", "call") else "field"
                value = shape(self.value(one.value, scope, how, one.name))
                if isinstance(value, Number) and (value.constant or value.site is not None and value.value is not None):
                    # A name of its own for the number.
                    holder = Number(value=value.value, call=value.call)
                    holder.site = value.site
                    holder.constant = fixed == "frozen" or fixed == "named" and one.name not in scope.file.changed
                    value.cell.to(holder.cell)
                    holder.cell.same.append(value.cell)
                    value = holder
                made.fields[one.name] = value
            elif one.kind == "listed":
                if one is node.fields[-1] and one.value.kind == "call":
                    values = self.call(one.value, scope)
                    value = values[0] if values else Value()
                else:
                    value = self.value(one.value, scope, "listed")
                made.listed.append(value)
                if isinstance(shape(value), Number):
                    made.fields[f"#{len(made.listed)}"] = value
                self.put(made, Number(Cell(MEASURE)), value)
            else:
                key = shape(self.value(one.key, scope, "key"))
                value = self.value(one.value, scope, "value")
                if isinstance(key, Value) and key.text is not None:
                    made.fields[key.text] = value
                else:
                    self.put(made, key, value)
        self.meet([*made.fields.values(), *made.listed])
        self.lay(node, scope, fixed)
        return made

    def lay(self, node, scope, fixed):
        """What a constructor as a whole says about the numbers in it."""
        listed = [one.value for one in node.fields if one.kind == "listed"]
        keyed = [one for one in node.fields if one.kind not in ("named", "listed")]
        numbers = [plain_number(v) for v in listed]
        if listed:
            self.stands([one.key for one in keyed], scope, "head")
            if None not in numbers and fixed:
                self.stands(listed, scope, "named")
            if len(numbers) > 3 and None not in numbers and all(b == a + 1 for a, b in zip(numbers, numbers[1:])):
                self.stands(listed, scope, "count")
        if len(node.fields) > 1 and blank(node):
            self.stands([one.value for one in node.fields], scope, "filler")

    @staticmethod
    def put(table, key, value):
        if isinstance(shape(key), Number):
            if table.key is None:
                table.key = Number()
            if isinstance(shape(table.key), Number):
                shape(key).cell.like(shape(table.key).cell)
        value = shape(value)
        if isinstance(value, Saved) and table.item is None:
            table.item = Reader.state(None, "hero", [])
        if table.item is None:
            table.item = like(value)
        flow(value, table.item)

    @staticmethod
    def meet(values):
        """What stands together, for a number whose domain depends on another."""
        values = [v for v in map(shape, values) if isinstance(v, Number)]
        for one in values:
            if one.site is not None and len(one.site.mates) < 40:
                one.site.mates.extend(v for v in values if v is not one)

    def unary(self, node, scope, how, call=""):
        if node.sign == "-" and node.of.kind == "number":
            return self.written(node.of, -node.of.value, node.at, scope, how, call)
        if node.sign == "-" and node.of.kind == "cast" and node.of.of.kind == "number":
            # `-1 :: Path` reads as -(1 :: Path).
            made = self.written(node.of.of, -node.of.of.value, node.at, scope, how, call)
            wanted = self.type(node.of.type, scope)
            flow(made, wanted)
            return wanted
        value = shape(self.value(node.of, scope, "calculated"))
        if node.sign == "-":
            if isinstance(value, Number):
                self.calculated(node.of, value, None, scope)
            return Number(Cell(MEASURE))
        return Number(Cell(MEASURE)) if node.sign == "#" else Value()

    def binary(self, node, scope, how, call=""):
        sign = node.sign
        if sign == "and":
            self.value(node.left, scope)
            self.facts.append(self.learned(node.left, scope))
            right = self.value(node.right, scope, how, call)
            self.facts.pop()
            return right
        if sign == "or":
            made = self.either([self.value(node.left, scope, how, call), self.value(node.right, scope, how, call)])
            self.stands([node.right], scope, "answer")
            return made
        if sign in ("==", "~=", "<", ">", "<=", ">="):
            how = "compared" if sign in ("==", "~=") else "limit"
            left, right = shape(self.value(node.left, scope, how)), shape(self.value(node.right, scope, how))
            if isinstance(left, Number) and isinstance(right, Number):
                left.cell.like(right.cell)
            elif isinstance(left, Unknown) and isinstance(right, Number):
                left.now = Number()
                left.now.cell.like(right.cell)
            elif isinstance(right, Unknown) and isinstance(left, Number):
                right.now = Number()
                right.now.cell.like(left.cell)
            return Value()
        left, right = shape(self.value(node.left, scope, "calculated")), shape(self.value(node.right, scope, "calculated"))
        if sign == "..":
            return Value()
        self.calculated(node.left, left, right, scope)
        self.calculated(node.right, right, left, scope)
        return Number(Cell(MEASURE))

    @staticmethod
    def calculated(node, value, other, scope):
        """A number that is added or multiplied measures, whatever it is."""
        if not isinstance(value, Number):
            return
        site = value.site
        if site is None or node.kind not in ("number", "unary"):
            value.cell.to(Cell(CALCULATED))
            return
        site.how = "calculated"
        value.cell.to(Cell(MEASURE))
        if isinstance(other, Number):
            site.beside.append(other.cell)

    # ------------------------------------------- what a condition tells

    def spell(self, node):
        """An expression as text, to find it again."""
        if node.kind == "name":
            return node.name
        if node.kind == "field":
            return f"{self.spell(node.of)}.{node.name}"
        if node.kind in ("group", "cast"):
            return self.spell(node.of)
        return "?"

    def learned(self, test, scope):
        """What holds behind a condition: `e.what == "raised"`."""
        if test.kind == "group":
            return self.learned(test.of, scope)
        if test.kind == "binary" and test.sign == "and":
            return {**self.learned(test.left, scope), **self.learned(test.right, scope)}
        if test.kind == "binary" and test.sign == "==":
            for one, other in ((test.left, test.right), (test.right, test.left)):
                call = other.value if other.kind == "text" else self.constant(other, scope)
                if call is not None and "?" not in self.spell(one):
                    return {self.spell(one): call}
        return {}

    def constant(self, node, scope):
        """The name of a constant."""
        if node.kind not in ("name", "field"):
            return None
        value = shape(self.value(node, scope))
        return value.call if isinstance(value, Number) else None

    def chosen(self, by, of, scope, event=None):
        """The domain that a `By` has here."""
        texts = [f"{self.spell(of)}.{by.selector}"]
        if event is not None and event.source:
            texts.append(f"{event.source}.{by.selector}")
        for facts in reversed(self.facts):
            for text in texts:
                if text in facts:
                    return by.domain(facts[text]) or MEASURE
        whens = getattr(event, "wanted", None)
        if whens and all(by.selector in when for when in whens):
            found = {by.domain(when[by.selector]) or MEASURE for when in whens}
            if len(found) == 1:
                return found.pop()
        return None

    # ------------------------------------------------------- functions

    def lambda_(self, node, scope, name=""):
        inner = scope.child({f"<{g}>": Unknown() for g in node.generics})
        made = self.bound(node, inner, name)
        made.node, made.scope, made.file, made.generics = node, scope, scope.file, node.generics
        self.run(made, inner)
        return made

    def bound(self, node, scope, name=""):
        """A function with fresh parameters."""
        params = [self.type(p.type, scope) if p.type is not None else Unknown() for p in node.params]
        records = [(p, shape(v)) for p, v in zip(node.params, params) if isinstance(shape(v), Table) and shape(v).event]
        for p, value in records:
            whens = [when for call, local in scope.file.members.items() if local == name and name
                     for when in self.bindings.get((scope.file.name, call), [])]
            value.wanted = whens
            if value.event.endswith("Result") and records[0][1] is not value:
                value.source = records[0][0].name
        results = [self.type(t, scope) for t in node.result] if node.result is not None else [Unknown() for _ in range(3)]
        return Function(params, results)

    def run(self, made, scope):
        names = {p.name: value for p, value in zip(made.node.params, made.params)}
        facts, self.facts = self.facts, []
        self.inside_with(names, made.node.body, scope, made.results)
        self.facts = facts

    def call(self, node, scope):
        callee = node.of
        if callee.kind == "name" and callee.name == "require" and node.args[0].kind == "text":
            return [self.require(node.args[0].value, scope.file)]
        if callee.kind == "field" and callee.name == "freeze" and len(node.args) == 1 and node.args[0].kind == "table":
            return [self.table(node.args[0], scope, "frozen")]
        of = shape(self.value(callee, scope))
        if isinstance(of, Function) and of.builtin:
            if isinstance(of.builtin, world.Member):
                return self.member(of.builtin, node, scope)
            return self.library(of.builtin, node, scope)
        args = [self.value(a, scope, "argument") for a in node.args]
        self.meet(args)
        unused = [a for a in node.args if plain_number(a) == 0]
        if len(unused) > 2:
            self.stands(unused, scope, "filler")
        if isinstance(callee, luau.Node) and callee.kind == "field" and callee.method:
            args.insert(0, self.value(callee.of, scope))
        if isinstance(of, Unknown):
            of.now = of = Function([Unknown() for _ in args], [Unknown(), Unknown(), Unknown()])
        if not isinstance(of, Function):
            return [Unknown()]
        if of.node is not None and self.depth < 4 and self.short(of.node):
            fresh = of.scope.child({f"<{g}>": Unknown() for g in of.generics})
            made = self.bound(of.node, fresh)
            made.node, made.scope, made.file = of.node, of.scope, of.file
            self.give(args, made.params)
            self.depth += 1
            self.run(made, fresh)
            self.depth -= 1
            # The function itself learns what its callers bring as well.
            return made.results
        self.give(args, of.params)
        return of.results

    def short(self, node):
        if id(node) not in self.trees:
            self.trees[id(node)] = _size(node)
        return self.trees[id(node)] <= SHORT

    @staticmethod
    def give(args, params):
        for arg, param in zip(args, params):
            arg = shape(arg)
            if isinstance(param, Unknown) and param.now is None and isinstance(arg, Number):
                # A parameter of any type means what its first argument means.
                param.now = Number(value=arg.value, call=arg.call)
                arg.cell.like(param.now.cell)
            elif isinstance(shape(param), Number) and isinstance(arg, Number):
                shape(param).value, shape(param).call = arg.value, arg.call
            flow(arg, param)

    def member(self, member, node, scope):
        """A call of a handle."""
        args = [shape(self.value(a, scope, "argument")) for a in node.args]
        self.meet(args)
        calls = {}
        for (name, kind), arg in zip(member.args, args):
            if isinstance(arg, Value):
                calls[name] = arg.text
            if isinstance(arg, Number):
                call = arg.call
                if call is None and arg.value is not None and isinstance(kind, Domain):
                    call = next(iter(kind.called(arg.value)), None)
                calls[name] = call or (str(arg.value) if arg.value is not None and kind == world.INT else None)

        def by(one):
            # An amount can decide too, and one that is worked out is no special case.
            call = calls.get(one.selector)
            return one.domain(call) or MEASURE if call else one.other if one.of is None else None
        for (_, kind), arg in zip(member.args, args):
            flow(arg, interface(kind, by))
        return [interface(member.result, by)]

    THINGS = {"unit": domains.CREATURE, "units": domains.CREATURE, "artifact": domains.ITEM, "spell": domains.SPELL,
              "skill": domains.SKILL}

    def library(self, name, node, scope):
        """What a function of the language or of the runtime does."""
        args = [shape(self.value(a, scope, "argument")) for a in node.args]
        library, _, call = name.partition(".")

        def goes(arg, kind):
            if isinstance(arg, Number):
                arg.cell.to(Cell(kind))

        if library == "state":
            return [self.state(call, args)]
        if library == "game":
            if call == "name" and len(args) == 2:
                goes(args[1], self.THINGS.get(args[0].text) if isinstance(args[0], Value) else None)
            elif call in ("trait", "skillRate") and args:
                goes(args[0], domains.CREATURE if call == "trait" else domains.SKILL)
                for arg in args[1:]:
                    goes(arg, MEASURE)
            elif call == "keep" and len(args) == 2 and isinstance(args[1], Function):
                return args[1].results
            elif call == "measure":
                goes(args[1], MEASURE)
                if len(args) > 2 and isinstance(args[2], Table):
                    for part, kind in (("creature", domains.CREATURE), ("resource", domains.RESOURCE)):
                        goes(shape(args[2].fields.get(part, Value())), kind)
                    for part in ("rank", "level", "low", "high", "quantity"):
                        goes(shape(args[2].fields.get(part, Value())), MEASURE)
                return [Number(Cell(MEASURE))]
            elif call == "roll":
                # A roll among names is a name again: `G.roll(0, 6)` a resource.
                self.stands(node.args, scope, "roll")
                made = Number()
                Cell(DRAWN).to(made.cell)
                for arg in args:
                    if isinstance(arg, Number):
                        arg.cell.to(made.cell)
                return [made]
            elif call == "setting":
                return [Number(Cell(MEASURE))]
            return [Value()]
        if name in ("table.freeze", "table.clone", "assert") and args:
            return [args[0]]
        if name in ("ipairs", "pairs") and args:
            return [Walk(args[0])]
        table = args[0] if args and isinstance(args[0], Table) else None
        if args and isinstance(args[0], Unknown) and library == "table":
            args[0].now = table = Table(key=Number(Cell(MEASURE)))
        if library == "table" and table is not None:
            if table.item is None:
                table.item = Unknown()
            if call == "insert":
                if len(args) == 3:
                    goes(args[1], MEASURE)
                self.add(table, args[-1])
                if len(args) == 2:
                    table.listed.append(args[-1])
                return []
            if call == "find":
                left, right = shape(table.item), args[1]
                if isinstance(left, Unknown) and isinstance(right, Number):
                    left.now = left = Number()
                if isinstance(left, Number) and isinstance(right, Number):
                    left.cell.like(right.cell)
                elif isinstance(right, Unknown):
                    flow(right, left)
                return [Number(Cell(MEASURE))]
            if call == "remove":
                return [table.item]
            if call == "sort":
                if len(args) > 1 and isinstance(args[1], Function):
                    for param in args[1].params:
                        flow(table.item, param)
                return []
            if call in ("unpack", "move"):
                return [table.item, table.item, table.item]
            return [Value()]
        if name == "table.create":
            made = Table(key=Number(Cell(MEASURE)), item=Unknown())
            goes(args[0], MEASURE)
            if len(args) > 1:
                self.add(made, args[1])
            return [made]
        if name in ("unpack", "next") and table is not None:
            return [table.item, table.item, table.item]
        if library == "math":
            if call in ("min", "max", "clamp"):
                # A name that is kept within bounds is still that name.
                made = Number()
                for arg in args:
                    if isinstance(arg, Number):
                        arg.cell.to(made.cell)
                return [made]
            for arg in args:
                goes(arg, MEASURE)
            return [Number(Cell(MEASURE)), Number(Cell(MEASURE))]
        if library == "bit32":
            for arg in args:
                goes(arg, BITS)
            return [Number(Cell(BITS))]
        for arg in args:
            goes(arg, MEASURE)
        return [Number(Cell(MEASURE)) if name in ("tonumber", "string.byte", "string.find", "select") else Value()]

    @staticmethod
    def add(table, value):
        if isinstance(shape(value), (Number, Table)) and isinstance(shape(table.item), Unknown):
            shape(table.item).now = like(shape(value))
        if isinstance(shape(value), Saved) and isinstance(shape(table.item), Unknown):
            shape(table.item).now = Reader.state(None, "hero", [])
        flow(value, table.item)

    def state(self, call, args, known=None, owner=None):
        """A saved field. Everybody who opens it by its name means the same."""
        text = args[0].text if args and isinstance(args[0], Value) else None
        cell = self.saved.setdefault((call, text), Cell()) if text else Cell()
        cell.saved = True
        if known is not None:
            cell.known = known
        value = Number(cell)
        lone = call in ("game", "profile")
        if call == "profile" and len(args) > 1:
            flow(args[1], value)
        owner = [] if lone else [owner or (Number(Cell(domains.SIDE)) if call == "side" else Unknown())]
        return Saved({"get": Function([Unknown(), *owner], [value]), "set": Function([Unknown(), *owner, value], []),
                      "on": Function([Unknown(), *owner], [Value()]), "mark": Function([Unknown(), *owner, Value()], [])})


class Walk(Value):
    """`ipairs(table)`"""
    def __init__(self, table):
        super().__init__()
        self.table = table


class Scope:
    def __init__(self, outer, file, names):
        self.outer, self.file, self.names = outer, file, names
        self.begins = {}                             # where a local of a block starts to count

    def child(self, names=None):
        return Scope(self, self.file, dict(names or {}))

    def visible(self, at):
        """The locals that a place of the file sees, the innermost first."""
        scope, seen = self, set()
        while scope is not None:
            for name, value in scope.names.items():
                if name not in seen and scope.begins.get(name, -1) < at and name[0] != "<":
                    seen.add(name)
                    yield name, value
            scope = scope.outer

    def find(self, name):
        scope = self
        while scope is not None:
            if name in scope.names:
                return scope.names[name]
            scope = scope.outer
        return None
