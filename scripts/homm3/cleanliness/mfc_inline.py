"""homm3.cleanliness.mfc_inline - MFC 4.2's inline members and their bodies
written out by hand in the editors.

MFC's inline members (`_AFX*_INLINE` definitions in the staged AFX*.INL
files) expand at their callers, so retail shows their bodies. The editors'
original source called the members; a reconstruction that writes the body
(`::EnableWindow(pWnd->m_hWnd, ...)`, `::SendMessage(h, BM_GETCHECK, 0, 0)`,
`rc.right - rc.left`) is debt. The inventory reads the headers and
classifies each body:

  api       `::Api(m_hWnd, ...)`: a wrapper of one Win32 call on the
            object's handle (window, DC, GDI object, menu, image list) or on
            the object itself (`::PtInRect(this, point)`, matched as `&rect`)
  message   `::SendMessage(m_hWnd, MSG, ...)`: a control's message wrapper
  field     `return a - b;` over the object's own fields (CRect::Width)
  data      `GetData()->nField`: CString's accessors

`find_sites(code, inventory)` returns (offset, kind, member) for every
place in stripped source whose text matches a classified body. A match is a
candidate: a raw HWND that never was a CWnd keeps its Win32 call.
"""
from __future__ import annotations

import re
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

INLINE_DEF = re.compile(
    r"_AFX\w*_INLINE\s+[^;{}()]*?\b(\w+)::(~?\w+)\s*\(([^)]*)\)\s*(?:const\s*)?\{")
# The wrapped handle: a window, device context, GDI object, menu, image
# list, or the object itself (CRect/CPoint/CSize wrap the Win32 structs).
_HANDLES = ("m_hWnd", "m_hDC", "m_hAttribDC", "m_hObject", "m_hMenu", "m_hImageList", "this")
_API = re.compile(r"::(\w+)\s*\(\s*(" + "|".join(_HANDLES) + r")\b")
_MESSAGE = re.compile(r"::SendMessage\s*\(\s*m_hWnd\s*,\s*([A-Z][A-Z0-9_]*)\b")
_FIELD = re.compile(r"^\s*return\s+([a-z]\w*)\s*-\s*([a-z]\w*)\s*;\s*$")
_DATA = re.compile(r"GetData\s*\(\s*\)\s*->\s*(n\w+)")
# Win32 calls MFC wraps that are also used on plain HWNDs everywhere; the
# census reports them only with an m_hWnd argument.
_HWND_ONLY = frozenset({"IsWindow", "GetParent", "SendMessage", "PostMessage"})


@dataclass(frozen=True)
class Inline:
    owner: str
    name: str
    kind: str        # api | message | field | data
    key: str         # the API, message constant, field pair or data member

    @property
    def member(self) -> str:
        return f"{self.owner}::{self.name}"


def _body(text: str, open_brace: int) -> str:
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_brace + 1:i]
    return ""


def _strip_asserts(body: str) -> str:
    return re.sub(r"\bASSERT(?:_VALID)?\s*\((?:[^()]|\([^()]*\))*\)\s*;", "", body)


def parse(text: str) -> list[Inline]:
    out = []
    for m in INLINE_DEF.finditer(text):
        body = _strip_asserts(_body(text, m.end() - 1))
        owner, name = m.group(1), m.group(2)
        message = _MESSAGE.search(body)
        api = _API.search(body)
        field = _FIELD.match(body)
        data = _DATA.search(body)
        if message:
            out.append(Inline(owner, name, "message", message.group(1)))
        elif api and api.group(1) not in _HWND_ONLY:
            out.append(Inline(owner, name, "api", f"{api.group(1)}@{api.group(2)}"))
        elif field:
            out.append(Inline(owner, name, "field", f"{field.group(1)}-{field.group(2)}"))
        elif data and owner == "CString":
            out.append(Inline(owner, name, "data", data.group(1)))
    return out


def include_dirs(root: Path) -> list[Path]:
    """The SP3 overlay first (it replaces afxwin1.inl), then the toolchain's
    MFC INCLUDE."""
    return [root / "build/mfc-sp3/include",
            root / "build/homm3-toolchain-vc6-sp3/msvc/mfc/INCLUDE"]


@lru_cache(maxsize=4)
def inventory(root: Path) -> tuple[Inline, ...]:
    seen: dict[str, Path] = {}
    for directory in include_dirs(Path(root)):
        if not directory.is_dir():
            continue
        for path in sorted(directory.iterdir()):
            name = path.name.lower()
            if name.startswith("afx") and name.endswith(".inl") and name not in seen:
                seen[name] = path
    out: list[Inline] = []
    for name, path in sorted(seen.items()):
        out.extend(parse(path.read_text(errors="replace")))
    return tuple(out)


def find_sites(code: str, items) -> list[tuple[int, str, str]]:
    """(offset, kind, member) for each hand-written body in `code`."""
    by_api: dict[str, list[Inline]] = {}
    by_message: dict[str, list[Inline]] = {}
    fields: dict[tuple[str, str], list[Inline]] = {}
    data: dict[str, list[Inline]] = {}
    for item in items:
        if item.kind == "api":
            by_api.setdefault(item.key, []).append(item)
        elif item.kind == "message":
            by_message.setdefault(item.key, []).append(item)
        elif item.kind == "field":
            a, b = item.key.split("-")
            fields.setdefault((a, b), []).append(item)
        else:
            data.setdefault(item.key, []).append(item)
    out = []
    if by_message:
        pattern = re.compile(r"\bSendMessage[AW]?\s*\((?:[^,;()]|\([^()]*\))*,\s*("
                             + "|".join(sorted(by_message)) + r")\b"
                             r"|\bSendMessage[AW]?\s*\(\s*(" + "|".join(sorted(by_message)) + r")\b")
        for m in pattern.finditer(code):
            key = m.group(1) or m.group(2)
            out.append((m.start(), "message", _members(by_message[key])))
    if by_api:
        apis = sorted({key.split("@")[0] for key in by_api})
        pattern = re.compile(r"::(" + "|".join(apis) + r")[AW]?\s*\(\s*([^,;()]*(?:\([^()]*\))?)")
        for m in pattern.finditer(code):
            argument = m.group(2).strip()
            for key, owners in by_api.items():
                api, handle = key.split("@")
                if api != m.group(1):
                    continue
                if (handle == "this" and argument.startswith("&")) or (
                        handle != "this" and (handle in argument or "GetSafeH" in argument)):
                    out.append((m.start(), "api", _members(owners)))
                    break
    for (a, b), owners in fields.items():
        pattern = re.compile(r"\b(\w+)\s*(?:\.|->)\s*" + a + r"\s*-\s*\1\s*(?:\.|->)\s*" + b + r"\b")
        for m in pattern.finditer(code):
            out.append((m.start(), "field", _members(owners)))
    for key, owners in data.items():
        for m in re.finditer(r"GetData\s*\(\s*\)\s*->\s*" + key + r"\b", code):
            out.append((m.start(), "data", _members(owners)))
    return sorted(out)


def _members(items) -> str:
    return "/".join(sorted({i.member for i in items}))
