"""Compile feature text to literal spans and typed substitutions for the native linker."""
from pathlib import Path
import re
from string import Formatter

NAME = re.compile(r"[a-z][a-zA-Z0-9_]{0,31}")
# Message names are also member names in the C++17 consumer.
RESERVED = frozenset("""
alignas alignof and and_eq asm auto bitand bitor bool break case catch char char16_t char32_t
class compl const constexpr const_cast continue decltype default delete do double dynamic_cast
else enum explicit export extern false float for friend goto if inline int long mutable namespace
new noexcept not not_eq nullptr operator or or_eq private protected public register reinterpret_cast
return short signed sizeof static static_assert static_cast struct switch template this thread_local
throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while
xor xor_eq
""".split())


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

    if "messages" in content:
        entries = content["messages"]
        if not content.get("builtin") or type(entries) is not dict or not entries or len(entries) > 256:
            raise ValueError(f"{feature} expected messages owned by a built-in")
        for key in entries:
            if not NAME.fullmatch(key) or key in RESERVED or "__" in key:
                raise ValueError(f"{feature} invalid message name {key}")
        content["messages"] = {key: phrase(key, value) for key, value in entries.items()}
    for rule in content.get("bindings", []):
        if type(rule) is dict and "receipt" in rule:
            rule["receipt"] = phrase("receipt", rule["receipt"])


def headers(modules):
    """Emit the engine's typed calls and link contracts, never the wording."""
    tags = {"num": set(), "str": set()}
    members, link = ["struct Messages {"], []
    for feature, content in sorted(modules.items()):
        if "messages" not in content:
            continue
        if feature in RESERVED or "__" in feature or feature == "load":
            raise ValueError(f"{feature} invalid message owner")
        patterns = sorted(content["messages"].items())
        names = ", ".join(f'"{key}"' for key, _ in patterns)
        members.append("    struct {")
        link.extend([f'    if (feature == "{feature}") {{', f'        data.record({{{names}}});'])
        for key, pattern in patterns:
            fields = pattern["fields"]
            if len(fields) > 1:
                args = []
                for field in fields:
                    name, _, spec = field.partition(":")
                    if name in RESERVED or "__" in name:
                        raise ValueError(f"{feature}.{key} invalid argument name {name}")
                    tag = "num" if spec else "str"
                    tags[tag].add(name)
                    args.append(f"{tag}::{name}")
                members.append(f"        NamedMessage<{', '.join(args)}> {key};")
            else:
                arg = ("int64_t" if fields[0].endswith(":int") else "std::string") if fields else ""
                members.append(f"        Message<{arg}> {key};")
            quoted = ", ".join(f'"{field}"' for field in fields)
            link.append(f'        {feature}.{key}.load(data, "{key}", {{{quoted}}});')
        members.append(f"    }} {feature};")
        link.extend(["        return;", "    }"])
    members.extend(["    void load(const std::string& feature, const Rules::Node& data);", "};"])
    declarations = []
    for tag, value in (("num", "int64_t"), ("str", "std::string")):
        declarations.append(f"namespace {tag} {{")
        declarations.extend(f"struct {name} {{ {value} value; }};" for name in sorted(tags[tag]))
        declarations.append("}")
    return {"native_messages.inc": declarations + members, "native_messages_link.inc": link}


if __name__ == "__main__":
    import sys
    from pack import ROOT, collect, publish
    _, modules, _ = collect([ROOT])
    for filename, lines in headers(modules).items():
        publish(Path(sys.argv[1]) / filename, ("\n".join(lines) + "\n").encode())
