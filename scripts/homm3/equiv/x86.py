"""Decode one function body into instructions and basic blocks.

Recursive descent from offset 0 with capstone; relocation fields become
symbolic operands, so a body never depends on its own link addresses. A
`jmp [table + r*4]` whose table is a same-function DIR32 run is decoded as a
switch with its ordered targets. Index tables of bytes (`mov cl, [tbl + r]`)
stay symbolic `.self` addresses and are read back by the simulator.
"""
from __future__ import annotations

from dataclasses import dataclass, field

import capstone
from capstone import x86 as X

from homm3.equiv.loader import Body, DIR32, REL32

_MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
_MD.detail = True

FAMILY = {}
for fam, parts in {
        'eax': ('eax', 'ax', 'al', 'ah'), 'ecx': ('ecx', 'cx', 'cl', 'ch'),
        'edx': ('edx', 'dx', 'dl', 'dh'), 'ebx': ('ebx', 'bx', 'bl', 'bh'),
        'esp': ('esp', 'sp', None, None), 'ebp': ('ebp', 'bp', None, None),
        'esi': ('esi', 'si', None, None), 'edi': ('edi', 'di', None, None)}.items():
    for name, part in zip(parts, ('32', '16', 'l8', 'h8')):
        if name:
            FAMILY[name] = (fam, part)

JCC = {'je', 'jne', 'jb', 'jae', 'ja', 'jbe', 'jl', 'jge', 'jg', 'jle',
       'js', 'jns', 'jo', 'jno', 'jp', 'jnp'}


class DecodeError(Exception):
    pass


@dataclass(frozen=True)
class Reg:
    fam: str
    part: str            # '32', '16', 'l8', 'h8'

    def __str__(self):
        for name, fp in FAMILY.items():
            if fp == (self.fam, self.part):
                return name
        return self.fam


@dataclass(frozen=True)
class Imm:
    value: int           # sign-correct 32-bit value
    sym: str | None = None   # relocated: symbol + value as addend

    def __str__(self):
        return f"{self.sym}+{self.value:#x}" if self.sym else f"{self.value:#x}"


@dataclass(frozen=True)
class Mem:
    size: int
    base: Reg | None
    index: Reg | None
    scale: int
    disp: int
    sym: str | None = None
    seg: str | None = None

    def __str__(self):
        parts = []
        if self.seg:
            parts.append(self.seg + ':')
        inner = []
        if self.base:
            inner.append(str(self.base))
        if self.index:
            inner.append(f"{self.index}*{self.scale}")
        if self.sym:
            inner.append(self.sym)
        if self.disp or not inner:
            inner.append(f"{self.disp:#x}")
        return f"{''.join(parts)}m{self.size * 8}[{'+'.join(inner)}]"


@dataclass(frozen=True)
class Label:
    offset: int

    def __str__(self):
        return f"L{self.offset:x}"


@dataclass
class Insn:
    off: int
    size: int
    mnem: str
    ops: tuple
    raw: bytes
    regs_read: tuple = ()      # implicit + explicit capstone names
    regs_write: tuple = ()
    eflags: int = 0
    targets: tuple = ()        # Label successors for jcc/jmp/switch
    table: tuple = ()          # switch targets in table order
    text: str = ''
    noreturn: bool = False

    def __str__(self):
        return f"{self.off:5x}: {self.mnem} {', '.join(map(str, self.ops))}"


@dataclass
class Block:
    start: int
    insns: list = field(default_factory=list)
    succs: list = field(default_factory=list)   # block starts


@dataclass
class Function:
    name: str
    insns: dict          # off -> Insn
    blocks: dict         # start -> Block
    entry: int
    body: Body


def _sign32(v):
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v & 0x80000000 else v


def _reg(insn, r):
    if r == 0:
        return None
    name = insn.reg_name(r)
    if name not in FAMILY:
        raise DecodeError(f"unsupported register {name} in {insn.mnemonic} {insn.op_str}")
    return Reg(*FAMILY[name])


def _decode_one(body: Body, off: int) -> Insn:
    data = body.data
    try:
        insn = next(_MD.disasm(data[off:off + 16], off))
    except StopIteration:
        raise DecodeError(f"undecodable bytes at {off:#x}") from None
    if insn.prefix[0] in (0xF0,):
        raise DecodeError(f"lock prefix at {off:#x}")
    reloc_at = {}
    for site in range(off, off + insn.size):
        rel = body.relocs.get(site)
        if rel:
            reloc_at[site - off] = rel
    disp_rel = reloc_at.get(insn.disp_offset) if insn.disp_size == 4 else None
    imm_rel = reloc_at.get(insn.imm_offset) if insn.imm_size == 4 else None
    used = {k for k, r in reloc_at.items() if r is disp_rel or r is imm_rel}
    if set(reloc_at) - used:
        raise DecodeError(f"relocation not on an operand field at {off:#x}: {insn.mnemonic} {insn.op_str}")
    mnem = insn.mnemonic
    ops = []
    targets = ()
    for op in insn.operands:
        if op.type == X.X86_OP_REG:
            name = insn.reg_name(op.reg)
            if name.startswith('st'):
                ops.append(('st', int(name[3]) if '(' in name else 0))
            else:
                ops.append(_reg(insn, op.reg))
        elif op.type == X.X86_OP_IMM:
            if mnem in JCC or mnem in ('jmp', 'call', 'jecxz', 'loop'):
                if imm_rel:
                    if imm_rel.symbol == '.self':
                        ops.append(Label(imm_rel.addend + off + insn.size))
                        targets = (ops[-1],)
                    else:
                        ops.append(Imm(imm_rel.addend, imm_rel.symbol))
                else:
                    tgt = op.imm & 0xFFFFFFFF
                    if not 0 <= tgt < len(data):
                        raise DecodeError(f"branch outside body at {off:#x}")
                    ops.append(Label(tgt))
                    targets = (ops[-1],)
            elif imm_rel:
                ops.append(Imm(imm_rel.addend, imm_rel.symbol))
            else:
                ops.append(Imm(_sign32(op.imm) if op.size == 4 else op.imm & ((1 << (8 * op.size)) - 1)))
        elif op.type == X.X86_OP_MEM:
            m = op.mem
            seg = insn.reg_name(m.segment) if m.segment else None
            if seg is None and insn.prefix[1] in (0x64, 0x65, 0x2E, 0x36, 0x3E, 0x26):
                seg = {0x64: 'fs', 0x65: 'gs', 0x2E: 'cs', 0x36: 'ss', 0x3E: 'ds',
                       0x26: 'es'}[insn.prefix[1]]
            if seg not in (None, 'fs', 'ds', 'ss', 'es'):
                raise DecodeError(f"segment {seg} at {off:#x}")
            if seg in ('ds', 'ss', 'es'):
                seg = None
            disp, sym = _sign32(m.disp), None
            if disp_rel:
                disp, sym = disp_rel.addend, disp_rel.symbol
                if sym == '__except_list':
                    # the compiler's absolute symbol for the TIB head, fs:[0]
                    sym = None
            ops.append(Mem(op.size, _reg(insn, m.base), _reg(insn, m.index),
                           m.scale if m.index else 1, disp, sym, seg))
        else:
            raise DecodeError(f"operand type {op.type} at {off:#x}")
    read, write = insn.regs_access()
    return Insn(off, insn.size, mnem, tuple(ops), bytes(insn.bytes),
                tuple(insn.reg_name(r) for r in read),
                tuple(insn.reg_name(r) for r in write), insn.eflags,
                targets, (), f"{mnem} {insn.op_str}")


def _switch_table(body: Body, insn: Insn) -> tuple:
    mem = insn.ops[0]
    if mem.sym != '.self' or mem.base is not None or mem.index is None or mem.scale != 4:
        raise DecodeError(f"unsupported indirect jump at {insn.off:#x}: {insn.text}")
    start, out = mem.disp, []
    site = start
    while True:
        rel = body.relocs.get(site)
        if rel is None or rel.kind != DIR32 or rel.symbol != '.self':
            break
        out.append(Label(rel.addend))
        site += 4
    if not out:
        raise DecodeError(f"empty jump table at {insn.off:#x}")
    return tuple(out)


def decode(body: Body) -> Function:
    insns: dict[int, Insn] = {}
    leaders = {0}
    work = [0]
    data_ranges = []
    while work:
        off = work.pop()
        while off not in insns:
            if off >= len(body.data):
                raise DecodeError(f"fell off the body at {off:#x}")
            ins = _decode_one(body, off)
            insns[off] = ins
            nxt = off + ins.size
            m = ins.mnem
            if m in JCC or m in ('jecxz', 'loop'):
                if not ins.targets:
                    raise DecodeError(f"conditional branch to a symbol at {off:#x}")
                t = ins.targets[0].offset
                leaders.update((t, nxt))
                work.append(t)
                off = nxt
            elif m == 'jmp':
                if ins.targets:
                    leaders.add(ins.targets[0].offset)
                    work.append(ins.targets[0].offset)
                elif isinstance(ins.ops[0], Mem):
                    ins.table = _switch_table(body, ins)
                    ins.targets = tuple(dict.fromkeys(ins.table))
                    data_ranges.append((ins.ops[0].disp, ins.ops[0].disp + 4 * len(ins.table)))
                    for lab in ins.targets:
                        leaders.add(lab.offset)
                        work.append(lab.offset)
                # jmp to an external symbol / register: a tail transfer
                break
            elif m in ('ret', 'retf', 'int3', 'hlt', 'ud2'):
                break
            elif m == 'call' and noreturn_call(body, ins):
                ins.noreturn = True
                break
            else:
                off = nxt
    for lo, hi in data_ranges:
        for o in insns:
            if lo <= o < hi:
                raise DecodeError(f"jump table overlaps code at {o:#x}")
    # overlapping instructions
    ends = sorted(insns)
    for a, b in zip(ends, ends[1:]):
        if a + insns[a].size > b:
            raise DecodeError(f"overlapping instructions at {a:#x}/{b:#x}")
    blocks: dict[int, Block] = {}
    order = sorted(insns)
    cur = None
    for o in order:
        if cur is None or o in leaders:
            if cur is not None and not cur.succs and _falls(cur.insns[-1]):
                cur.succs = [o]
            cur = Block(o)
            blocks[o] = cur
        cur.insns.append(insns[o])
        ins = insns[o]
        if _ends_block(ins):
            cur.succs = _succs(ins)
            cur = None
    if cur is not None:
        last = cur.insns[-1]
        nxt = last.off + last.size
        if _falls(last):
            if nxt not in insns:
                raise DecodeError(f"block falls through to non-code at {nxt:#x}")
            cur.succs = [nxt]
    # fix fallthrough into a leader for blocks that did not end with a branch
    for b in blocks.values():
        last = b.insns[-1]
        if not _ends_block(last) and not b.succs:
            b.succs = [last.off + last.size]
    return Function(body.name, insns, blocks, 0, body)


NORETURN = {'__CxxThrowException@8', '_exit', '__exit', '_abort', '__amsg_exit',
            '?_Xran@std@@YAXXZ', '?_Xlen@std@@YAXXZ', '__purecall'}


def noreturn_call(body: Body, ins: Insn) -> bool:
    """A call that cannot return: a known no-return callee, or one with
    nothing but padding after it to the end of the body."""
    op = ins.ops[0] if ins.ops else None
    if isinstance(op, Imm) and op.sym in NORETURN:
        return True
    rest = body.data[ins.off + ins.size:]
    return all(b in (0x90, 0xCC) for b in rest)


def _falls(ins):
    return not _ends_block(ins) or ins.mnem in JCC or ins.mnem in ('jecxz', 'loop')


def _ends_block(ins):
    return ins.noreturn or ins.mnem in JCC or ins.mnem in ('jmp', 'ret', 'retf', 'int3', 'hlt', 'ud2', 'jecxz', 'loop')


def _succs(ins):
    m = ins.mnem
    if m in JCC or m in ('jecxz', 'loop'):
        # [taken, fallthrough]
        return [ins.targets[0].offset, ins.off + ins.size]
    if m == 'jmp':
        return [t.offset for t in ins.targets]
    return []
