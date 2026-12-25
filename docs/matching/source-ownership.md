# Function source ownership

Dreamcast CodeView's procedure source file and line identify the original
location of a written function definition. Compiler-generated special members
are distinguished by the type record's `CV_fldattr_t.compgenx` bit, whose
[format is defined by Microsoft](https://github.com/microsoft/microsoft-pdb/blob/master/include/cvinfo.h).
Their procedure lines are not treated as written source bodies. An explicit
Windows definition replacing such a member remains a fatal `GENERATED` case
until implicit generation is restored or the exact Windows-specific definition
is reviewed in `win_only.tsv`. The CodeView compiland identifies a place
where that definition was emitted. For header and inline functions,
Dreamcast object offsets never decide source order; retained Windows RVAs
decide it only within one retail emission run (below).

The source-ownership audit uses libclang only to enumerate active definitions,
physical source locations, qualified names and signatures. It includes methods
inside classes and inline helpers without VA annotations. VC6 SP3 under Wine
and the pinned Complete executable remain the authorities for x86 code.

Hand-written copies of standard-library containers are project definitions
and receive the same ownership checks. Restore the proven library type and
its real operations instead of exempting the copied methods. Retained library
bodies use `VA_COMPGEN` with the canonical template element identity; the
label join must not disguise a project class as an STL specialization. For
example, the obstacle container is `std::vector<combatManager::TObstacle>`;
its `_Ucopy`, `_Ufill` and `size` claims name `TObstacle`.
The resource cache likewise uses its native `std::map`: `MAP_FIND` and
`MAP_INSERT` name the public map operations, while `TREE_FIND` and
`TREE_LOWER_BOUND` identify the separate underlying tree methods. Named
class keys, such as `TCacheMapKey`, remain distinct from string keys.

Written predicate `operator()` bodies own `VA` annotations directly, like
other written functions. The label scanner rejects the retired `FUNCTOR_CALL`
enrollment and binds direct claims by the operator's qualified owner. This
does not change the separate `VA_COMPGEN` claims for retained library sort
specializations that call or expand those predicates.

Run the audit with:

```
homm3 source-ownership
homm3 source-ownership --json
```

The separate bidirectional census checks that every Dreamcast procedure is
accounted for as well as every active authored definition:

```
homm3 source-inventory
homm3 source-inventory --module advmgr --module townmgr
homm3 source-inventory --json
homm3 source-inventory --tsv build/reconciliation/inventory.tsv
```

Full builds run both checks. The census writes
`build/reconciliation/inventory.tsv` and `inventory.json`; any unexplained
entry or invalid identity fails the gate. A module view limits displayed rows,
while exclusion integrity and raw-roster validation remain repository-wide.
Clang collection errors are failures, never empty successful inventories.

Each DC procedure emission has a row under its actual compiland. Repeated
header emissions and concrete template instances can resolve to one canonical
authored body with the proven owner and signature. Positively recovered inline
origins are also listed. This compares source identities, not the number of
functions emitted by different compilers: a helper expanded by retail still
needs its canonical source body and callers. An inactive reference stub does not account for that body.

The statuses distinguish `matched`, `documented_dc_only`,
`documented_win_only`, `sod_evidence`, `mac_evidence`, `other_image`,
`missing_source`, `missing_dc`, and `invalid_source`. All but the last three
account for an entry. A match establishes source identity;
the VC6 byte comparison measures reconstruction accuracy separately. Complete
retail address admission and a high byte score do not establish complete source
coverage or prove that an assigned name is correct.

The census verifies the generated procedure roster against every procedure in
the pinned executable's raw NB11 records. Missing, extra, duplicate, or renamed
rows fail. Regenerate it with
`python3 -m homm3.analysis.dc_extract --functions`; never hand-edit the evidence
CSV. This path reads module ownership directly from NB11 and avoids the legacy
text importer's inherited-module error for CRT library members.

`config/source/dc_only.tsv` contains game-source exclusions for focused review.
`config/source/dc_only_generated.tsv` holds compiler-generated and external-library
exclusions, including STLport and SDK/runtime bodies. Both lists exclude exact
CodeView identities (source file, function, source line) with documented reasons.
The gates read their union and reject duplicate identities across the two files.
A definition Dreamcast lacks needs other native evidence: the SoD 3.1
game's body (an `OD_ADDRESS` claim or a `paired`/`ambiguous` row of the
banked `config/od_baseline.tsv` under the definition's decorated name, a
file-local `name@unit` key only in its own unit), the Mac build's body (a
`MAC_ADDRESS` claim), or a reviewed exemption. Such a body accounts for the
definition (`sod_evidence`, `mac_evidence`); it cannot waive a Dreamcast
procedure of the same name with another interface (`invalid_source`,
`SIGNATURE`) or another owner (`OWNER`). A function the lane has just
recovered resolves once the coordinator banks the SoD ledger.
An unreconstructed function is not automatically DC-only. `config/source/win_only.tsv` admits exact
Windows definition identities (physical file, qualified function, signature)
without a Dreamcast counterpart. `config/source/win_only_modules.tsv` separates whole
Windows-only modules and library definitions, including RMG and Victor, from
those individual interface reviews. Both Windows lists are checked together,
including by the local-class ownership check. Neither can waive a misplaced DC
function.
Inferred helper boundaries without a proven DC declaration use that same
`win_only.tsv` mechanism, with the caller evidence and uncertainty recorded in
the reason. They remain visible as `documented_win_only`, not as proven DC
inline bodies. Both gates check the exact file/function/signature key; a
disposition cannot make an unaccounted DC procedure disappear from the census.
Unused entries and duplicate or incomplete entries are errors.
The bidirectional census also rejects a DC exclusion that hides a live,
same-owner counterpart with the same interface, even if both tables contain
exclusions. A genuine pressing-specific signature change can need one exact row
in each table, with retail evidence explaining the relationship. Offset hints
cannot borrow a differently named function or another identifiable overload.

External-library and compiler-emission differences also need exact reviewed
rows. Their reasons must distinguish an implicit member supplied by the source
class, a retired platform operation, and library code owned by a vendor source.
Those are accounting dispositions, not assertions that every listed routine is
absent from retail. Missing implementation alone is never a disposition.

Ordinary definitions retain retail RVA progression in their owning source
modules, enforced by the VA gate. They do not advance the separate CodeView
source-order stream: the older DC build can order retained functions differently
(for example, townObject's constructor and CTownNetMsgHandler::HandleGiftMsg).
Header bodies, explicit inlines and helpers without a retail claim follow
CodeView line order. The VA gate obtains inline definitions from the AST, so a source-local
class body also follows source order independently of its COMDAT address.

Header bodies and explicit inlines of one source that retail emits in one
run come out behind the first function that needs them, and a body needed
by another body of the run joins it later (CMPInputDlg's constructor pulls
CMPEdit::SetFocus in behind it), so their retail order is checked with the
reference graph by `homm3 order check`
([emission order](../vc6/emission-order.md#inline-bodies-of-one-function-come-out-in-definition-order)),
not here. Such a pair takes no Dreamcast line check. Every other pair of
header bodies, including bodies retail never emitted out of line and bodies
emitted behind different source functions, is compared with CodeView's
lines: `ORDER ... (DC x) follows ... (DC y)`. That finding is a lead, not a
failure. Dreamcast is an older build; SoD 3.1 and Complete can place a body
elsewhere (mapcell's `readSeerData`), and a move needs all the evidence to
agree ([placement evidence](../reference/placement-evidence.md)). The audit
prints the leads apart from its violations and writes them to
`build/reconciliation/dc-order-leads.tsv`, which `homm3 order doc` lists in
placement-evidence.md. A reviewed `order_placements.tsv` row still takes a
pair out of the list, and an unused row is still an error.

Header definitions retain their CodeView owner and source order; a
VA annotation belongs on the canonical header body, even when its retained
out-of-line copy was emitted by another translation unit. An unannotated
inline has the same ownership obligation.

The audit runs as a fatal gate in full builds. Its preprocessor undefines
`__clang__` and sets `_MSC_VER=1200` so project definitions guarded for VC6
remain visible; the private
`HOMM3_SOURCE_OWNERSHIP` analysis define keeps VA metadata available in `va.h`.
Editor-only alternatives and inactive code are excluded. A compiler guard cannot exempt a written constructor, destructor or
template specialization from ownership review.
An explicit `@stub` placeholder comment inside an active definition is also
fatal (`ACTIVE-STUB`), including unannotated helpers and header bodies.
Literal strings containing the marker and real empty constructors are not
placeholders. This catches an integrated stub even when its name, signature
and source owner are all correct. Keep Dreamcast reference procedures in the
debug corpus and reviewed exclusions in the TSVs, rather than source stubs.

Clang skips body semantics so
its handling of VC6 local-variable lookup cannot change the source inventory;
it supplies active declaration locations, and the scanner checks the following
balanced body. Parse errors remain fatal. Tests cover constructors with member
initializers, unannotated templates, inactive stubs and header annotations.

Header annotations are projected onto VC6-emitted symbols. The AST supplies the
annotated mangled name even when LLVM IR omits inline annotation metadata. An
existing banked RVA prefers its comparison carrier if that object still
emits the symbol. If it stops emitting and no unique replacement can be chosen,
the active annotated body still supplies
the name and the banked carrier is retained: comparison records missing output
without losing the retail claim or its MAX/history. An absent or inactive body
cannot use this fallback. New claims require a unique emitter or an unambiguous retail
neighbour among actual emitters. The header owns the name and definition; the comparison carrier does
not establish historical source ownership. Header bodies also participate in
per-function source hashing. The gate also checks every annotated active definition's exact mangled identity
against extracted claims, including source-local inline bodies whose annotations
LLVM IR omits. For a header body, a VA left on an inactive .cpp stub or a
compiler-emission enrollment cannot substitute for annotating that body.
No separate header-symbol ledger is maintained.
The same fallback applies to an active source-local inline body only when its
own TU and RVA already have a baseline entry. It cannot admit new claims or
excuse an ordinary function missing from the compiled object. Anonymous
namespace members retain their private scope: the join accepts VC6's embedded
first-declaration filename (source or owner header) in place of Clang's
namespace hash only when the owning module
and entire member signature agree and the candidate is unique.
For a retained member of a class template, attach a concrete selector to the
canonical generic definition instead of copying a specialization into its
comparison TU:

```cpp
template<size_t N>
// VA instance: bitset_iterator<144>::operator*
VA(0x0048eb40, 0x14)
// VA instance: bitset_iterator<145>::operator*
VA(0x004d4ca0, 0x14)
typename std::bitset<N>::reference bitset_iterator<N>::operator*() const
{
    return (*m_bits)[m_position];
}
```

The scanner resolves the selector in an unsaved libclang name probe; it never
writes or compiles that probe. The selected member must resolve to the exact
physical token of the annotated generic declaration. A different overload,
sibling member, or explicit specialization cannot borrow the annotation.
Each selector immediately precedes its own VA annotation. Several such pairs
may share the same generic body: ownership counts it once, while projection,
identity checking and carrier selection handle every concrete claim. Duplicate
addresses/selectors and unpaired comments are fatal. Selectors support unambiguous ordinary
members, `operator*`, `operator()` and destructors of class templates. Constructors
use a typed parameter list, such as
`Point<unsigned int>::Point(const unsigned int&, const unsigned int&)`.
Free function templates use their concrete template name, for example
`identity<unsigned int>` or `operator< <unsigned int>`. Put `template<...>`
before the selector comment and VA attribute on an out-of-class definition.
Constructor probes create typed argument expressions only in an unsaved AST;
they are never compiled, executed, or added to game code. Overloads and explicit
specializations must resolve to the annotated generic body's exact source token.
Requested constructor parameter types must also equal the resolved declaration's
canonical types: aliases are accepted, implicit conversions and cv/ref changes are not.
Malformed, ambiguous, or foreign-body selectors are fatal. The header body owns source hashing and
CodeView placement, while the selected concrete name identifies the comparison
instance. This uses the existing header-carrier rules and no generated-function
enrollment for a handwritten body.
For a tree keyed by a class template with one primitive argument, generated
claims name the concrete specialization, such as `Point_unsigned_int`.
Signed and unsigned instances retain distinct ownership; a public typedef
does not erase the template argument in the compiler's symbol identity.
The Clang/VC6 spelling bridge for free `operator<` templates confirms the
primitive argument and full ABI suffix against an actually emitted VC6 symbol.
Renamed definitions retain their identity in an attached source comment of the
form `// Original: Class::Name; Owner.h:123, dc 0x1234.`. The gate reads this
explicit procedure bridge and still checks its owning file and source order.
Where a later native name replaced Dreamcast's, `// Evidence: Dreamcast calls
this Class::Name.` binds the older spelling in the same way.
Incidental mentions in other comments do not establish an identity.
Two physical definitions cannot bind the same unambiguous written CodeView
function. This is a fatal `DUPLICATE`, including when a same-arity adapter
overload borrows another helper's identity. Repeated DC emissions count as one
source identity; distinct formal overloads retain separate identities.
The documented naming pass changes ordinary operation case and underscores.
The audit compares those spellings while retaining containing-type identity,
formal signatures, owner checks, duplicate checks and source-order checks.
Colliding normalized operations still require an unambiguous source identity.
Variadic signatures retain the ellipsis separately from the fixed parameter
count. CodeView's trailing `T_NOTYPE` argument marker and Clang's function
variadic flag must agree; an ellipsis inside a callback parameter does not
make its enclosing function variadic.
The inventory also reads named methods from full CodeView class field lists,
including overload lists. A method without a procedure record remains a
declaration-only identity: the field list proves its signature and generated
status, but supplies no body file or line. Such a written counterpart is a
fatal `UNLOCATED` finding until its body ownership/order is recovered, unless
the SoD 3.1 game keeps the body (`sod_evidence`). A missing
procedure alone cannot justify a Windows-only exemption or borrowing another
overload's procedure line.

Positive foreign-header line rows inside a caller can recover an inline body
even when it has no standalone procedure. Attach a reviewed binding immediately
above that definition, with an evidence comment explaining the instructions:

```cpp
// DC DrawCursorAlpha expands the Bitmap16Bit overload here, loading its
// map/width/height/pitch before calling the raw DrawHeroAlpha member.
// @dc-inline-origin: 0x17e5 0x7a1e8
void drawHeroAlpha(/* the declared bitmap-overload parameters */) const { /* ... */ }
```

The first value is the exact CodeView field-list function type; the second is
the inline source-row address. The gate requires that type to name the same
unlocated, non-generated member, and the address to have one foreign-header
source row strictly inside a known caller from that module. It recovers the
file and line from the pinned symbols, then applies the usual signature, owner,
order and duplicate-body checks. Different statement addresses cannot authorize
two bodies for one declaration. This annotation records a semantic review;
the line table alone does not name the inlinee. It cannot override an existing
procedure origin or turn an ordinary out-of-line definition into an inline.

A reviewed Windows return-interface change is also distinct from an unlocated
implementation of the same declaration. An exact `win_only.tsv` row can admit
that change only when both parsed return types are known and different, and
the DC counterpart has no recovered body. For example, Complete's
`CheckSetMouseDirection` returns a pointer-change byte consumed by its caller,
whereas DC only declares a `void` method. An emitted or recovered DC body still
needs its proper source owner. When only a matching declaration survives, an
exact reviewed `win_only.tsv` entry can also document that the body's DC
owner/order is unknown. Such an entry must state that evidence limit; it is not
proof of Windows-only semantics and cannot waive a conflicting signature or an
available procedure origin.

An out-of-line member that the Dreamcast class record declares and the image
never emits (its linker dropped the unreferenced body) has its own reviewed
binding. Attach it immediately above the definition, with the evidence comment:

```cpp
// Loki h3maped 0x08196628 writes a default header and reserves 10,000
// directory records. Its body stands between GetFileSize and getDataPtr.
// @dc-unemitted-body: 0x46a5 loki:0x08196628 create__7LODFilePCc
int LODFile::create(const char* filename)
```

The first value is the exact CodeView field-list function type. The second
cites the native body that evidences the definition: the Loki editor's address
and its g++ 2.95 mangled symbol. The gate admits the body only when all of
these hold:

1. The Dreamcast roster locates written procedures of that class in the very
   source that holds the definition (deleting destructors and other compiler
   emissions do not count), and the definition is an ordinary non-inline,
   non-template member defined out of line there.
2. Name, field-list type, formal types, constness and return type are the
   declared ones. CodeView primitive `0x20` reads `unsigned char` for a lowered
   `bool`; that one difference is accepted for a parameter, and only where the
   cited symbol's own parameter is `b`. A return type has no such witness and
   must agree as written.
3. The cited symbol names the same operation, class, constness and arity. The
   reader takes ordinary named members with builtin, class and enum parameters
   behind pointer, reference, const and sign modifiers; any other symbol is
   unread and proves nothing.
4. The body has no line, so it joins no source-order comparison and may not
   carry `DC_ADDRESS`, `@dc-inline-origin` or `@dc-declaration-only`.

One declaration binds one body across this route and `@dc-declaration-only`.
As there, an exact `win_only.tsv` row stating the evidence limit accounts for
the body in the inventory; the row alone still "hides a CodeView counterpart".
The route cannot bind a declaration that has a procedure or a recovered inline
row, and a missing or malformed annotation leaves the `UNLOCATED` finding.
For example, the `TAutoArrayPtr<char>` and `TResourcePtr<TTextResource>` copy
constructors have distinct ordinary field-list declarations, while only their
pointer constructors have procedure records. The region image vector in
the campaign editor at 0x41b4e0 expands the resource pointer's transfer.
The unused array pointer copy constructor remains a declaration. TCheatCode's
unused default constructor and GetCode likewise remain declaration-only until
body evidence exists. This does not waive the UNLOCATED check for an active
implementation or authorize dropping a definition required by a caller.
Field-list declaration sequence
does not establish definition order. Template type-family comparison preserves
the containing type, pointers/references and qualifiers when selecting these
identities; repeated procedure emissions still do not permit duplicate bodies.
Unpaired library or implicit `VA_COMPGEN` enrollments are reported separately
as code-emission debt. Their bodies can stop emitting when callers change;
ownership does not require artificial instantiation or a particular inlining
decision. The retail enrollment and its comparison history remain intact.
This does not excuse a written body: its direct annotation, ownership and
mangled identity are still checked. Anonymous initialization thunks retain
their deliberate synthetic names.

The older cleanliness metric admits a unique source-local class when
its CodeView methods originate in that .cpp and have no competing header origin.
For Complete-only classes, the exact member identities in `win_only.tsv` supply
the reviewed source owner instead. This cannot override a CodeView owner and
does not admit duplicate definitions or a class in another file. There is no
second class-exemption ledger.
Duplicate or unproven local views remain violations. This permits restoring
original local classes without raising a blanket cleanliness allowance.
Direct classes in a global anonymous namespace are private to their source
module. CodeView can therefore prove separate copies of the same class name
in several .cpp files. Each copy must have a matching source-module origin,
the anonymous scope, and a single physical definition in that file; a header,
unproven module, different namespace or duplicate remains a violation.
Member enums stay inside those proven local classes. This exception applies
only at direct class scope; method-local enums, unproven nested classes and
file-scope enums remain subject to the cleanliness gate.

Collection covers admitted game translation units, their active project headers,
and standalone project headers outside that include closure. Every C/C++ source file must be admitted in the manifest; files outside it
fail coverage, including empty files. Formal CodeView argument types and member constness resolve
overloads independently of optimized debug parameter records. Const conversion
operators retain their member qualifier even though Clang reports them as
conversion-function cursors rather than ordinary method cursors.
An unmatched formal argument count or member constness is a fatal `SIGNATURE`
case, rather than borrowing another overload's source location. A genuine
platform signature change or new Windows-only overload needs its exact filter
entry with retail evidence. A source annotation may identify the related
CodeView procedure, but it cannot waive the arity or constness check. Matching
renamed definitions still use those annotations to recover ownership.

The ownership inventory has no accepted backlog. Every active definition must
resolve to its canonical CodeView source identity or an exact, reviewed Windows
filter entry. Platform filters include retained Windows APIs and documented
Complete additions; they are not substitutes for recovering a missing helper
body or repairing its class, signature or source file.

A source scan does not refresh compiled objects or extracted claim fragments.
After moving or renaming definitions, the full build regenerates those inputs
before the gate checks projected header claims and emitted symbol identities.
A clean source inventory by itself does not certify that compilation or the
subsequent claim-identity checks passed.
