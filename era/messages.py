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

    def group(entries, section=""):
        if type(entries) is not dict or not entries or len(entries) > 256:
            raise ValueError(f"{feature}.{section}expected a nonempty group of messages")
        result = {}
        for key, value in entries.items():
            if not NAME.fullmatch(key) or key in RESERVED or "__" in key:
                raise ValueError(f"{feature} invalid message name {key}")
            if not section and type(value) is dict:
                result[key] = group(value, key + ".")
            else:
                result[key] = phrase(section + key, value)
        return result

    if "messages" in content:
        if not content.get("builtin"):
            raise ValueError(f"{feature} expected messages owned by a built-in")
        content["messages"] = group(content["messages"])
    for rule in content.get("bindings", []):
        if type(rule) is dict and "receipt" in rule:
            rule["receipt"] = phrase("receipt", rule["receipt"])


def headers(modules):
    """Emit the engine's typed calls and link contracts, never the wording."""
    tags = {"num": set(), "str": set()}
    members, link = ["struct Messages {"], []

    def signature(path, fields):
        if not fields:
            return "Message<>"
        if len(fields) == 1:
            return "Message<int64_t>" if fields[0].endswith(":int") else "Message<std::string>"
        args = []
        for field in fields:
            name, _, spec = field.partition(":")
            if name in RESERVED or "__" in name:
                raise ValueError(f"{path} invalid argument name {name}")
            tag = "num" if spec else "str"
            tags[tag].add(name)
            args.append(f"{tag}::{name}")
        return f"NamedMessage<{', '.join(args)}>"

    def group(entries, path, source, indent):
        keys = sorted(entries)
        names = ", ".join(f'"{key}"' for key in keys)
        members.append(indent + "struct {")
        link.append(f'        {source}.record({{{names}}});')
        for key in keys:
            target = f"{path}.{key}"
            node = entries[key]
            # A compiled sentence has a list of fields. A section can
            # itself contain a sentence named "fields".
            if not isinstance(node.get("fields"), list):
                group(node, target, f'{source}.at("{key}")', indent + "    ")
                continue
            fields = node["fields"]
            members.append(f"{indent}    {signature(target, fields)} {key};")
            quoted = ", ".join(f'"{field}"' for field in fields)
            link.append(f'        this->{target}.load({source}, "{key}", {{{quoted}}});')
        members.append(f"{indent}}} {path.rsplit('.', 1)[-1]};")

    for feature, content in sorted(modules.items()):
        if "messages" not in content:
            continue
        if feature in RESERVED or "__" in feature or feature == "load":
            raise ValueError(f"{feature} invalid message owner")
        link.append(f'    if (feature == "{feature}") {{')
        group(content["messages"], feature, "data", "    ")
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
