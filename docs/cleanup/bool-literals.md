# `bool` from native names, `true`/`false` for it

`homm3 bool-literals` (scripts/homm3/cleanliness/bool_literals.py) parses every
unit of the three images with libclang and reports two kinds of finding;
`homm3 bool-literals --fix` rewrites both.

## declare: the native name says `bool`

Dreamcast `H3.EXE` keeps the decorated MSVC name of every public function and
global. The name encodes `bool` as `_N` and `unsigned char` as `E`:

    ?Draw@TSubWindow@@QAAX_NHH@Z   public: void TSubWindow::Draw(bool, int, int)

Its CodeView type records cannot tell the two apart: they lower `bool` to
primitive `0x20`, which `homm3 dreamcast show` prints as `unsigned char`. The
decorated name decides (AGENTS.md, Evidence). The Loki editor's g++ 2.95 names
encode `bool` as `b` and `unsigned char` as `Uc`
(`setBAllowComputer__6TEventb`), but carry no return or data types.

The tool demangles the Dreamcast names with `llvm-undname`, reads the Loki
dynsym table (`orig/editors/loki-1.0/h3maped.dynsym.tsv`, or
`HOMM3_LOKI_DYNSYM`), and pairs each with our declaration of the same
qualified name and arity whose other parameters agree (category, and class name
for pointers, references and records). A parameter, return (Dreamcast) or
global (Dreamcast) that is `bool` natively and another integer type here is a
`declare` finding; `--fix` retypes every redeclaration, the definition, and the
bases and overriders of a virtual. The reverse, `bool` here and another integer
natively, is reported as `declare-native` and left to review. Win32/MFC `BOOL`
parameters (`OnEnable(BOOL)`, `SetModifiedFlag(BOOL)`) are the API's `int`
even where the Loki port's override took `bool`, and are not findings.

A pointer or reference to `bool` natively (`PA_N`, `AA_N`) against one to
another byte here is the same finding: `unsigned char*` becomes `bool*`. A
position that is wider than a byte here (`int`, `long`) where the native name
says `bool` is reported as `declare-wide` and never retyped: VC6 lowers `bool`
to a byte, so a wider Windows type is a changed interface (Complete widened
Dreamcast's `bool magicTerrain` to a terrain id), not a lowered `bool`.

A retype that moves an exact function, with no natural source that restores
it, is kept as written: one row in `config/reviews/bool-literals.tsv`
(qualified name, position as a 1-based parameter number or `return`/`type`,
and the measured reason) and a one-line note beside the declaration. Reviewed
rows are not findings. `declare-native` and `declare-wide` rows are printed
for review and do not fail the command; `declare` and `literal` rows do.

Static functions and data members have no decorated name. A `b`-prefixed
CodeView `unsigned char` that is only tested and set to 0/1 is a `bool`
hypothesis, decided by building its users, not by this tool.

## literal: `0`/`1` meeting a `bool`

`0`, `1`, `FALSE` or `TRUE` converted to C++ `bool` as a call or constructor
argument, a default argument, a `bool` variable's or member's initializer, an
assignment to one, an aggregate element, or a return from a `bool` function is
respelled `false`/`true`. Not sites: anything converted to `int` or `BOOL`, a
literal written as a macro argument (its spelling belongs to the macro), a
template argument, anything inside a template, and conditions (`while (1)`).

## Bytes

VC6 passes, stores and returns `bool` exactly as `unsigned char`, and `true` is
`1`, so a literal respelling never moves an object. A retyped declaration
moves bytes only where the old type was not really `bool`: an `int` or `long`
parameter becomes a byte the callee reads with `movzx`/`test al`, and an `int`
expression reaching a new `bool` parameter is normalized with `setne`. Build
every unit a fix touches in every image; a declaration whose functions move is
reverted and recorded beside it.
