"""Compile feature text to literal spans and typed substitutions for scripts and receipts."""
import re
from string import Formatter

NAME = re.compile(r"[a-z][a-zA-Z0-9_]{0,31}")


def compile_text(source):
    if (type(source) is not str or not source.strip() or len(source.encode()) > 2048
            or not source.replace("\n", "").isprintable()):
        raise ValueError("expected nonempty message text of at most 2048 bytes")
    # Keep ordinary pack strings subject to the 220-byte content bound.
    # An empty literal in this stream alone is a line break.
    pieces, fields = [], {}
    for literal, name, spec, conversion in Formatter().parse(source):
        for i, line in enumerate(literal.split("\n")):
            if i:
                pieces.append("")
            while line:
                end = min(220, len(line))
                while len(line[:end].encode()) > 220:
                    end -= 1
                pieces.append(line[:end])
                line = line[end:]
        if name is None:
            continue
        if conversion is not None or not NAME.fullmatch(name) or spec not in ("", "int"):
            raise ValueError(f"invalid substitution {name!r}, use {{name}} or {{amount:int}}")
        if fields.setdefault(name, spec) != spec:
            raise ValueError(f"inconsistent type for {name}")
        pieces.append((name,))
    if len(fields) > 16 or len(pieces) > 256:
        raise ValueError("too many substitutions or fragments")
    # A translation can reorder and repeat fields. Only names and types
    # participate in the call signature. Indices never escape the compiler.
    order = sorted(fields)
    return {
        "fields": [key + (":int" if fields[key] else "") for key in order],
        "pieces": [order.index(p[0]) if isinstance(p, tuple) else p for p in pieces],
    }


def compile_feature(feature, content):
    def phrase(name, value):
        try:
            return compile_text(value)
        except ValueError as exc:
            raise ValueError(f"{feature}.{name} {exc}") from exc

    def group(entries, section=""):
        if type(entries) is not dict or not entries or len(entries) > 256:
            raise ValueError(f"{feature}.{section}expected a nonempty group of messages")
        result = {}
        for key, value in entries.items():
            if not NAME.fullmatch(key) or "__" in key:
                raise ValueError(f"{feature} invalid message name {key}")
            if not section and type(value) is dict:
                result[key] = group(value, key + ".")
            else:
                result[key] = phrase(section + key, value)
        return result

    if "messages" in content:
        content["messages"] = group(content["messages"])
    for rule in content.get("bindings", []):
        if type(rule) is dict and "receipt" in rule:
            rule["receipt"] = phrase("receipt", rule["receipt"])


def declarations(modules):
    """Emit the exact signatures the Lua author calls, without embedding translations."""
    from events import field

    lines = ["--!strict", "-- Generated from the selected content roots.", "export type Messages = {"]

    def group(entries, indent):
        for name, value in sorted(entries.items()):
            prefix = indent + "read " + field(name) + ": "
            if not isinstance(value.get("fields"), list):
                lines.append(prefix + "{")
                group(value, indent + "    ")
                lines.append(indent + "},")
                continue
            args = []
            for decl in value["fields"]:
                key, _, tag = decl.partition(":")
                args.append("read " + field(key) + (": number" if tag else ": string"))
            argument = "{" + ", ".join(args) + "}" if args else ""
            lines.append(prefix + "(" + argument + ") -> string,")

    group({k: v["messages"] for k, v in modules.items() if "messages" in v}, "    ")
    lines += ["}", "", "return (nil :: unknown) :: Messages"]
    return "\n".join(lines) + "\n"
