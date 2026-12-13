"""homm3.delink.eh_band - carve retail's packed /GX EH funclet band into its owners.

WHAT THE BAND IS.  cl 5.0 compiles every `/GX` function that owns a destructible
object into two pieces: the body, and a small EXECUTE COMDAT (`.text$x`) holding
that function's EH funclets -

    <unwind funclet 0>   mov ecx,[ebp-X] ; jmp <dtor>      \\ one per unwind state,
    <unwind funclet 1>   lea ecx,[ebp-Y] ; jmp <dtor>      /  in state order
    <registration stub>  mov eax,<FuncInfo> ; jmp __CxxFrameHandler

and the function's prologue does `push OFFSET <registration stub>` to build its
EXCEPTION_REGISTRATION. Under /O1 it can instead pass the stub in EAX to
__EH_prolog. The verifier uses prolog_groups() for that form, keeping
delink data enrollment separate.

THE DERIVATION IS RETAIL-ONLY.  For every function a unit claims:
  1. scan its retail body for `push imm32` where imm32 lands on a `b8 .. e9 ..`
     stub inside `.text` - that is its registration stub;
  2. read the `FuncInfo` the stub loads (magic 0x19930520) and walk its unwind map
     for the funclet addresses (and the try-block map's catch handlers, if any);
  3. the group is [min(funclet addr), stub + 10) - the stub is always last.

THE SYMBOLS MIRROR cl's OWN LABELS:

    __ehunwind$<owner>$<n>   the n-th unwind funclet, n counted in ADDRESS order
    __ehreg$<owner>          [stub, stub + 10), the registration stub
    __ehfuncinfo$<owner>     the 32-byte `_s_FuncInfo` record the stub loads
    __ehunwindmap$<owner>    the `8 * maxState` unwind map that follows it

Both data extents are PROVEN out of the record rather than assumed: the blob
enrolls only when its own `pUnwindMap` word points at `funcinfo + 32` and its
try-block / ip-to-state maps are empty.

Ported wholesale from the old tree; `groups()` takes the same
{rva: (name, unit, size)} names_map, which pdb_synth now derives from the Model.
"""

from __future__ import annotations

import struct
from dataclasses import dataclass
from pathlib import Path

FUNCINFO_MAGIC = 0x19930520
PUSH_IMM32 = 0x68
MOV_EAX_IMM32 = 0xB8
CALL_REL32 = 0xE8
JMP_REL32 = 0xE9
STUB_SIZE = 10          # `b8 imm32` + `e9 rel32`

EHREG_PREFIX = "__ehreg$"
EHUNWIND_PREFIX = "__ehunwind$"
EHFUNCINFO_PREFIX = "__ehfuncinfo$"
EHUNWINDMAP_PREFIX = "__ehunwindmap$"

#: cl 5.0's `_s_FuncInfo` record, as the shipped image states it.
FUNCINFO_SIZE = 32
#: `_s_UnwindMapEntry` = {int toState; void (*action)();}
UNWIND_ENTRY_SIZE = 8


def registration_symbol(owner: str) -> str:
    return EHREG_PREFIX + owner


def unwind_symbol(owner: str, index: int) -> str:
    return f"{EHUNWIND_PREFIX}{owner}${index}"


def funcinfo_symbol(owner: str) -> str:
    return EHFUNCINFO_PREFIX + owner


def unwindmap_symbol(owner: str) -> str:
    return EHUNWINDMAP_PREFIX + owner


def is_band_symbol(name: str) -> bool:
    """True for the two CODE names this module carves."""
    return name.startswith(EHREG_PREFIX) or name.startswith(EHUNWIND_PREFIX)


def is_band_data_symbol(name: str) -> bool:
    """True for the two `.xdata$x` names this module carves."""
    return name.startswith(EHFUNCINFO_PREFIX) or name.startswith(EHUNWINDMAP_PREFIX)


@dataclass(frozen=True)
class Group:
    owner_rva: int
    owner: str
    unit: str
    funclets: tuple[int, ...]   # unwind funclet starts, ascending (== state order)
    stub: int                   # the registration stub
    funcinfo: int = 0           # the `_s_FuncInfo` the stub loads into eax
    states: int = 0             # its maxState == the unwind map's entry count
    packed: bool = False        # its unwind map begins at funcinfo + FUNCINFO_SIZE
    simple: bool = False        # ... and it has no try-block / ip-to-state map

    @property
    def start(self) -> int:
        return self.funclets[0] if self.funclets else self.stub

    @property
    def end(self) -> int:
        return self.stub + STUB_SIZE

    @property
    def funcinfo_size(self) -> int:
        """The blob's proven extent, or 0 when the record does not prove one."""
        if not (self.packed and self.simple) or self.states <= 0:
            return 0
        return FUNCINFO_SIZE + UNWIND_ENTRY_SIZE * self.states


class _Image:
    def __init__(self, path: Path):
        self.data = Path(path).read_bytes()
        pe = struct.unpack_from("<I", self.data, 0x3C)[0]
        count = struct.unpack_from("<H", self.data, pe + 6)[0]
        optional = struct.unpack_from("<H", self.data, pe + 20)[0]
        self.image_base = struct.unpack_from("<I", self.data, pe + 24 + 28)[0]
        self.sections = []
        for index in range(count):
            base = pe + 24 + optional + index * 40
            name = self.data[base:base + 8].rstrip(b"\0").decode("latin-1")
            vsize, vaddr, raw_size, raw_ptr = struct.unpack_from(
                "<IIII", self.data, base + 8)
            self.sections.append((name, vaddr, max(vsize, raw_size), raw_ptr, raw_size))
        text = next(s for s in self.sections if s[0] == ".text")
        self.text_lo, self.text_hi = text[1], text[1] + text[2]

    def read(self, rva: int, size: int) -> bytes | None:
        for _name, vaddr, vsize, raw_ptr, _raw_size in self.sections:
            if vaddr <= rva and rva + size <= vaddr + vsize:
                offset = raw_ptr + (rva - vaddr)
                if offset + size > len(self.data):
                    return None
                return self.data[offset:offset + size]
        return None


def _funclets(read, base: int, funcinfo_rva: int, *,
              relocs_in=None) -> tuple[set[int], int, bool, bool] | None:
    def records(rva, count, stride, *pointers):
        """Check the whole extent before expanding counts from the image."""
        size = count * stride
        raw = read(rva, size)
        if raw is None or len(raw) != size:
            return None
        if relocs_in is not None:
            # Only non-null pointer fields are HIGHLOW sites. Require the
            # exact list, including repeated actions in distinct state slots.
            expected = [rva + row + field for row in range(0, size, stride)
                        for field in pointers if struct.unpack_from("<I", raw, row + field)[0]]
            if relocs_in(rva, rva + size) != expected:
                return None
        return raw

    header = records(funcinfo_rva, 1, FUNCINFO_SIZE, 8, 16, 24)
    if header is None:
        return None
    magic, states, unwind_map, tries, try_map, n_ip, p_ip = struct.unpack_from(
        "<IiIiIiI", header, 0)
    if (magic != FUNCINFO_MAGIC or states < 0 or tries < 0 or n_ip < 0
            or bool(tries) != bool(try_map) or bool(n_ip) != bool(p_ip)):
        return None
    # The record itself states where its unwind map is; when that is the word
    # right after the record, the record's LENGTH is proven and the map is its
    # whole tail.
    packed = unwind_map - base == funcinfo_rva + FUNCINFO_SIZE
    simple = tries == 0 and n_ip == 0 and p_ip == 0
    out: set[int] = set()
    if states:
        entries = records(unwind_map - base, states, UNWIND_ENTRY_SIZE, 4)
        if entries is None:
            return None
        for index, (to_state, action) in enumerate(struct.iter_unpack("<iI", entries)):
            if not -1 <= to_state < index:
                return None
            if action:
                out.add(action - base)
    blocks = records(try_map - base, tries, 20, 16) if tries else b""
    if blocks is None:
        return None
    for low, high, catch_high, catches, handler_array in struct.iter_unpack("<iiiiI", blocks):
        if not 0 <= low <= high <= catch_high < states or catches <= 0:
            return None
        table = records(handler_array - base, catches, 16, 4, 12)
        if table is None:
            return None
        for _adjectives, _type, _disp, handler in struct.iter_unpack("<IIiI", table):
            out.add(handler - base)
    return out, states, packed, simple


def prolog_groups(image, parents: dict[int, tuple], prolog: int, handler: int) -> list[Group]:
    """Retail /O1 registrations with both runtime destinations known in this image."""
    pe = image.pe
    lo, hi = pe.text_span()
    if not (lo <= prolog < hi and lo <= handler < hi and prolog != handler):
        return []
    data = next((s for s in pe.sections if s["name"] == ".rdata"), None)
    if data is None:
        return []
    data_end = data["va"] + min(data["rsize"], data["vsize"])

    def read_data(rva, size):
        if data["va"] <= rva < rva + size <= data_end:
            return pe.read(rva, size)
        return None

    def operand(rva, branch, target):
        # mov eax, offset X followed by a direct call or tail jump. Only the
        # absolute operand is a HIGHLOW site; the displacement is signed.
        code = pe.read(rva, 10)
        if not code or len(code) != 10 or code[0] != MOV_EAX_IMM32 or code[5] != branch:
            return None
        pointer, displacement = struct.unpack_from("<Ixi", code, 1)
        if rva + 10 + displacement != target or image.relocs_in(rva, rva + 10) != [rva + 1]:
            return None
        return pointer - pe.image_base

    out = []
    for rva, (name, unit, size) in parents.items():
        if size < 10 or not lo <= rva < rva + size <= hi:
            continue
        stub = operand(rva, CALL_REL32, prolog)
        if stub is None or not rva + size <= stub <= hi - STUB_SIZE:
            continue
        info = operand(stub, JMP_REL32, handler)
        if info is None:
            continue
        parsed = _funclets(read_data, pe.image_base, info, relocs_in=image.relocs_in)
        if parsed is None:
            continue
        addresses, states, packed, simple = parsed
        if not packed or not states or not addresses or not all(lo <= a < stub for a in addresses):
            continue
        out.append(Group(rva, name, unit, tuple(sorted(addresses)), stub,
                         info, states, packed, simple))
    return out


def groups(exe: Path, names_map: dict[int, tuple], *, contiguous=True) -> list[Group]:
    """Every EH funclet group owned by a function `names_map` attributes to a unit.

    ``names_map`` is pdb_synth's ``{rva: (name, unit, size)}`` overlay (longer
    tuples are accepted; only the first three fields are read). Returned groups
    are sorted by start RVA and never overlap.
    """
    image = _Image(exe)
    found: dict[int, Group] = {}
    for rva in sorted(names_map):
        entry = names_map[rva]
        name, unit, size = entry[0], entry[1], entry[2]
        if len(entry) > 3 and entry[3] != "func":
            continue
        if size <= 0 or not unit:
            continue
        body = image.read(rva, size)
        if body is None:
            continue
        for offset in range(len(body) - 4):
            if body[offset] != PUSH_IMM32:
                continue
            stub = struct.unpack_from("<I", body, offset + 1)[0] - image.image_base
            if not image.text_lo <= stub < image.text_hi:
                continue
            code = image.read(stub, STUB_SIZE)
            if not (code and code[0] == MOV_EAX_IMM32 and code[5] == JMP_REL32):
                continue
            funcinfo = struct.unpack_from("<I", code, 1)[0] - image.image_base
            parsed = _funclets(image.read, image.image_base, funcinfo)
            if parsed is None:
                continue
            addresses, states, packed, simple = parsed
            if contiguous and addresses and max(addresses) >= stub:
                # A funclet at or past the registration stub would make the
                # group non-contiguous; refuse to guess an extent for it.
                continue
            found[stub] = Group(owner_rva=rva, owner=name, unit=unit,
                                funclets=tuple(sorted(addresses)), stub=stub,
                                funcinfo=funcinfo, states=states,
                                packed=packed, simple=simple)
    ordered = sorted(found.values(), key=lambda g: g.start)
    for previous, current in zip(ordered, ordered[1:]) if contiguous else ():
        if current.start < previous.end:
            raise ValueError(
                f"EH band groups overlap: 0x{previous.start:08x}..0x{previous.end:08x} "
                f"({previous.owner}) and 0x{current.start:08x} ({current.owner})")
    return ordered


def records(band: list[Group]) -> list[tuple[int, str, str, int]]:
    """``(rva, symbol, unit, size)`` rows for pdb_synth's names_map overlay."""
    out = []
    for group in band:
        bounds = list(group.funclets) + [group.stub]
        for index, start in enumerate(group.funclets):
            out.append((start, unwind_symbol(group.owner, index), group.unit,
                        bounds[index + 1] - start))
        out.append((group.stub, registration_symbol(group.owner), group.unit,
                    STUB_SIZE))
    return out


def data_records(band: list[Group]) -> list[tuple[int, str, str, int]]:
    """``(rva, symbol, unit, size)`` rows for the `.xdata$x` blob of each group.

    Two definitions per group, both with an extent the FuncInfo record itself
    proves (see `Group.funcinfo_size`); a group whose record does not prove one
    is silently absent rather than guessed at.
    """
    out = []
    for group in band:
        extent = group.funcinfo_size
        if not extent:
            continue
        out.append((group.funcinfo, funcinfo_symbol(group.owner), group.unit,
                    FUNCINFO_SIZE))
        out.append((group.funcinfo + FUNCINFO_SIZE, unwindmap_symbol(group.owner),
                    group.unit, extent - FUNCINFO_SIZE))
    return out
