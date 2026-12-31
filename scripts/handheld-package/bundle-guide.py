"""Run before checksums: python scripts/handheld-package/bundle-guide.py INPUT.zip OUTPUT.zip"""
from copy import copy
from pathlib import Path
import re
import sys
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[2]
docs = root / "docs/install"
prefix = "sanctuaryunbound/guide/"
manual = (docs / "INSTALL.md").read_bytes()
images = re.findall(r"!\[[^\]]*\]\(([^)]+)\)", manual.decode("utf-8"))
files = {"CLASSIC.md": (docs / "CLASSIC.md").read_bytes(), "INSTALL.md": manual, "INSTALL-LINUX.md": (docs / "INSTALL-LINUX.md").read_bytes()}
for name in images:
    if Path(name).name != name or Path(name).suffix not in (".png", ".svg"):
        raise ValueError(f"Unexpected guide image: {name}")
    files[name] = (docs / name).read_bytes()

source, target = map(Path, sys.argv[1:])
with ZipFile(source) as src:
    if not {"Diablo II - Sanctuary Unbound.sh", "sanctuaryunbound/migrate-saves", "sanctuaryunbound/sanctuaryunbound.aarch64"}.issubset(src.namelist()):
        raise ValueError("Expected the Sanctuary Unbound PortMaster package")
    with ZipFile(target, "x", ZIP_DEFLATED) as out:
        for item in src.infolist():
            if not item.filename.startswith(prefix):
                out.writestr(copy(item), src.read(item))
        for name, data in files.items():
            out.writestr(prefix + name, data)
    with ZipFile(target) as check:
        if check.testzip() or any(check.read(prefix + n) != b for n,b in files.items()):
            raise ValueError("Guide verification failed")
        for name in src.namelist():
            if not name.startswith(prefix) and check.read(name) != src.read(name):
                raise ValueError(name)
print("Verified:", ", ".join(files))
