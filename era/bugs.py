"""List ERA and WoG defects and dormant rules described by this checkout.

    python3 era/bugs.py             group the markers by file
    python3 era/bugs.py --markdown  format the same list as a page
    python3 era/bugs.py --json      freeze the evidence for the Luau work

A marker names its location in the frozen revision. A single issue can occur
in multiple functions and in the trigger inventory. Each marker needs a
disposition, but the marker count is not a count of distinct bugs.

The source uses "Original bug:" or "Original bug (script line):" with the
symptom and intended operation. "Original bug, probably:" marks uncertain
intent. Rules without an effect have "Dead in the original (why, line):",
where why is never called, never true, never read or no effect.
"""
import argparse
from dataclasses import asdict, dataclass
import csv
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parent
CODE = [(ROOT / "scripts", "*.luau", "--"), (ROOT.parent / "src", "*.cpp", "//"),
        (ROOT.parent / "include", "*.h", "//"), (ROOT, "*.py", "#")]
MARK = re.compile(r"(?:Original bug(?:, probably)?|(?P<dead>Dead in the original)"
                  r"(?= \((?:never (?:called|true|read)|no effect)\b))(?: \((?P<at>[^()]*)\))?:\s*")
LOOSE = re.compile(r"original (?:bug|mistake)|dead in the original", re.I)


@dataclass(frozen=True)
class Marker:
    id: str
    kind: str
    location: str
    text: str


def markers(source, number, text, location="", limit=None):
    """Split adjacent markers, including several bugs recorded for one trigger."""
    matches = list(LOOSE.finditer(text))
    for i, start in enumerate(matches):
        if limit is not None and start.start() >= limit:
            break                        # the next line has its own number
        name = f"{source}:{number}" + (f".{i + 1}" if i else "")
        match = MARK.match(text, start.start())
        if not match:
            raise ValueError(f"{name}: malformed bug or dormant rule marker: {text[start.start():][:120]}")
        end = matches[i + 1].start() if i + 1 < len(matches) else len(text)
        summary = text[match.end():end].strip()
        if not summary:
            raise ValueError(f"{name}: missing explanation")
        where = " ".join(x for x in (location, match["at"]) if x)
        kind = "bug"
        if match["dead"]:
            kind = "dormant"
        elif "probably" in match[0].lower() or summary.lower().startswith("probably") or (
                text[:start.start()].lower().endswith("probably ")):
            kind = "uncertain"
        yield Marker(name, kind, where, summary)


def comments():
    for folder, pattern, sign in CODE:
        # Top-level build tools also reproduce release behavior, including the text reader.
        paths = folder.glob(pattern) if folder == ROOT else folder.rglob(pattern)
        for path in sorted(paths):
            # The engine still contains files from the Windows code page.
            try:
                lines = path.read_text("utf-8").splitlines()
            except UnicodeDecodeError:
                lines = path.read_text("latin-1").splitlines()
            for i, line in enumerate(lines):
                _, found, text = line.partition(sign)
                if not found or not (LOOSE.search(text) or text.rstrip().lower().endswith(
                        ("original", "dead", "dead in", "dead in the"))):
                    continue
                first = text.strip()
                whole = [first]
                for more in lines[i + 1:]:
                    if not more.strip().startswith(sign):
                        break
                    whole.append(more.strip()[len(sign):].strip())
                yield from markers(path.relative_to(ROOT.parent).as_posix(), i + 1,
                                   " ".join(whole), limit=len(first))


def rows():
    for path in sorted((ROOT / "parity").glob("*.tsv")):
        with path.open(encoding="utf-8", newline="") as table:
            reader = csv.DictReader(table, delimiter="\t", quoting=csv.QUOTE_NONE)
            for row in reader:
                note = row.get("note", row.get("what")) or ""
                if LOOSE.search(note):
                    if "script" in row:
                        where = f"{row['script']}:{row['line']}"
                    elif "plugin" in row:
                        where = f"{row['plugin']} {row['where']}"
                    else:
                        where = next(iter(row.values()))
                    yield from markers(path.relative_to(ROOT.parent).as_posix(), reader.line_num, note, where)


def inventory():
    return [*comments(), *rows()]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    format = parser.add_mutually_exclusive_group()
    format.add_argument("--markdown", action="store_true")
    format.add_argument("--json", action="store_true")
    args = parser.parse_args()
    try:
        entries = inventory()
    except ValueError as exc:
        parser.error(str(exc))
    if args.json:
        print(json.dumps([asdict(entry) for entry in entries], ensure_ascii=False, indent=2))
        return
    for kind, title in (("bug", "Original bug markers"), ("uncertain", "Uncertain intent"),
                        ("dormant", "Rules that never run or have no effect")):
        chosen = [entry for entry in entries if entry.kind == kind]
        print(f"# {title} ({len(chosen)})")
        last = None
        for entry in chosen:
            file, _, line = entry.id.rpartition(":")
            if file != last:
                print(f"\n## {file}\n" if args.markdown else f"\n{file}")
                last = file
            where = f" [{entry.location}]" if entry.location else ""
            print(f"{'-' if args.markdown else ' '} {line}  {entry.text}{where}")
        print()


if __name__ == "__main__":
    main()
