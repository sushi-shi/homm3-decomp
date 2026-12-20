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
    check("disabled", "# No modules enabled\r\n")
    check("reject", "wog_first_money\nwog_first_money\n")
    check("reject", "es_hero_limit 5extra")
    check("reject", "nonexistent\n")
    check("reject", "api\n")
    check("reject", "", original[:-1])
    check("reject", "", b"wrong schema\n")
    check("reject", "bad", original + extra("bad", "return {onMystery = function() end}"))
    check("reject", "bad", original + extra("bad", 'return require("../bad")'))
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
