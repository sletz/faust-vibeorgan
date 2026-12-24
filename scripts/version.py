#!/usr/bin/env python3
"""The version of the project, the same in the Faust library, in the plugin and on the web page.

Usage: python3 scripts/version.py          print it, or fail if the files differ
       python3 scripts/version.py 0.6.0    write it everywhere
       python3 scripts/version.py --notes  print the section of this version in CHANGELOG.md
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FILES = {"dsp/pipeorgan.lib": re.compile(r'^(declare version ")([^"]*)(";)', re.M),
         "plugin/CMakeLists.txt": re.compile(r"^(project\(FaustVibeOrgan VERSION )(\S+)( )", re.M),
         "plugin/config.h": re.compile(r'^(#define PLUG_VERSION_STR ")([^"]*)(")', re.M),
         "web/index.html": re.compile(r"(<small>version )([^<]*)(</small>)")}
HEX = re.compile(r"^#define PLUG_VERSION_HEX (\S+)", re.M)

args = sys.argv[1:]
if args and args[0] != "--notes":
    if not re.fullmatch(r"\d+\.\d+\.\d+", args[0]):
        sys.exit(__doc__)
    for name, pattern in FILES.items():
        text, n = pattern.subn(rf"\g<1>{args[0]}\g<3>", (ROOT / name).read_text())
        if n != 1:
            sys.exit(f"{name}: {n} versions, one expected")
        if name.endswith("config.h"):
            a, b, c = map(int, args[0].split("."))
            text = HEX.sub(f"#define PLUG_VERSION_HEX 0x{a << 16 | b << 8 | c:08x}", text)
        (ROOT / name).write_text(text)

found = {name: [m[1] for m in pattern.findall((ROOT / name).read_text())] for name, pattern in FILES.items()}
number = int(HEX.search((ROOT / "plugin/config.h").read_text())[1], 16)
found["plugin/config.h (PLUG_VERSION_HEX)"] = [f"{number >> 16}.{number >> 8 & 255}.{number & 255}"]
versions = {v for vs in found.values() for v in vs}
if len(versions) != 1 or any(len(vs) != 1 for vs in found.values()):
    sys.exit("The versions differ:\n" + "\n".join(f"  {name}: {', '.join(vs) or 'none'}" for name, vs in found.items()))
version = versions.pop()

notes = re.search(rf"^## {re.escape(version)}\n(.*?)(?=^## |\Z)", (ROOT / "CHANGELOG.md").read_text(), re.M | re.S)
if not notes or not notes[1].strip():
    sys.exit(f"CHANGELOG.md has no section for {version}")
print(notes[1].strip() if args[:1] == ["--notes"] else version)
