"""Exercise the packaged scripts and deliberately invalid runtime inputs."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("spec", type=Path)
parser.add_argument("package", type=Path)
parser.add_argument("--wine", action="store_true")
args = parser.parse_args()
spec = args.spec.resolve()
command = (["wine"] if args.wine else []) + [spec]
original = args.package.read_bytes()
total = 0


def check(mode, config, package=original):
    global total
    (temp / "test.cfg").write_bytes(config.encode())
    (temp / "test.pack").write_bytes(package)
    result = subprocess.run(command + ["test.pack", "test.cfg", mode], cwd=temp,
                            timeout=45, capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(f"{mode} {config} failed ({result.returncode})\n{result.stdout}{result.stderr}")
    total += 1
    print(result.stdout.strip())


def extra(name, code):
    source = ("--!strict\n" + code + "\n").encode()
    return f"mod {name} 1 {len(source)}\n".encode() + source


with tempfile.TemporaryDirectory() as work:
    temp = Path(work)
    check("core", (ROOT / "tests/core.cfg").read_text())
    # Load every module simultaneously, even combinations with conflicting
    # gameplay policies. This stresses allocator overhead, not rule ordering.
    offset = original.index(b"\n") + 1
    modules = []
    while offset < len(original):
        end = original.index(b"\n", offset)
        kind, name, _, size = original[offset:end].split()
        if kind == b"mod":
            modules.append(name.decode("ascii"))
        offset = end + 1 + int(size)
    check("load", "\n".join(modules))
    check("disabled", "# No modules enabled\r\n")
    check("reject", "wog_first_money\nwog_first_money\n")
    check("reject", "es_hero_limit 5extra")
    check("reject", "nonexistent\n")
    check("reject", "api\n")
    check("reject", "", original[:-1])
    check("reject", "", b"wrong schema\n")
    check("reject", "bad", original + extra("bad", "return {onMystery = function() end}"))
    check("reject", "bad", original + extra("bad", 'return require("../bad")'))
    # The per-VM and aggregate budgets apply during startup as well.
    memory = "local s = string.rep('x', %d)\nreturn {onNewGame = function() return #s end}"
    check("reject", "big", original + extra("big", memory % (9 * 1024**2)))
    names = [f"heap{i}" for i in range(24)]
    heaps = b"".join(extra(name, memory % (6 * 1024**2)) for name in names)
    check("load", names[0], original + heaps)
    check("reject", "\n".join(names), original + heaps)
    for body in [
        "r.bonuses[0].gold = -1",
        "r.bonuses[0].gold = 0/0",
        "r.bonuses[0].gold = 1.25",
        "r.bonuses[0].gold = 1000001",
        'r.bonuses[0].gold = "1"',
        "r.bonuses[0].wood = nil",
        "r.bonuses[0].foo = true",
        "r.bonuses[0] = nil",
        "r.bonuses[8] = {}",
        "e.players[0].human = false",
        'require("./api").profile.wog_first_money = 0',
        'require("./api").profile = {}',
        "r.bonuses[0].gold = 1; error('stop')",
        "while true do end",
        "local s = string.rep('0123456789', 1000000)",
        "local r = math.random()",
        'local f = io.open("game.exe")',
    ]:
        code = "return {onNewGame = function(e,r) " + body + " end}"
        check("invalid", "wog_first_money\nbad", original + extra("bad", code))
    print(f"{total} package and runtime cases passed")
