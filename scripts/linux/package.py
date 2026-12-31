#!/usr/bin/env python3
"""Package a Linux Desktop binary under the name used by the updater."""
import argparse
import io
from pathlib import Path
import re
import struct
import tarfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version", help="Exact GitHub release tag compiled into the binary")
    parser.add_argument("executable", type=Path)
    parser.add_argument("output_directory", type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"v\d{1,4}\.\d{1,4}(?:\.\d{1,4})?(?:[-.](?:test|beta|rc)[.-]?\d{1,4})?", args.version):
        parser.error("Use a release tag such as v0.529 or v0.529-test1.")
    executable = args.executable.read_bytes()
    if (executable[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<H", executable, 18)[0] != 62
            or args.version.encode("ascii") + b"\0" not in executable):
        parser.error("Expected an x86-64 Linux ELF with the matching compiled version.")

    scripts = Path(__file__).resolve().parent
    repo = scripts.parents[1]
    root = f"Sanctuary-Unbound-{args.version}-Linux-x86_64"
    archive_path = args.output_directory / f"{root}.tar.gz"
    files = {
        "d2port": args.executable,
        "Add to Steam.sh": scripts / "Add to Steam.sh",
        "Sanctuary Unbound.sh": scripts / "Sanctuary Unbound.sh",
        "update.py": scripts / "update.py",
        "UpdateMessages.json": scripts.parent / "windows/UpdateMessages.json",
        "update-icon.png": repo / "assets/linux/update-icon.png",
        "INSTALL-LINUX.md": scripts / "INSTALL-LINUX.md",
        "CLASSIC.md": repo / "docs/install/CLASSIC.md",
        "INSTALL.md": repo / "docs/install/INSTALL.md",
        "pack-game-data.ps1": repo / "tools/pack-game-data.ps1",
        "LICENSE": repo / "LICENSE",
        "THIRD-PARTY-NOTICES.md": repo / "THIRD-PARTY-NOTICES.md",
    }
    for image in (repo / "assets/windows/Steam Artwork").glob("*.png"):
        files["Steam Artwork/" + image.name] = image
    for image in (repo / "docs/install").iterdir():
        if image.suffix in (".png", ".svg"):
            files[image.name] = image
    with tarfile.open(archive_path, "x:gz") as archive:
        for name, source in files.items():
            contents = source.read_bytes()
            if name.endswith(".sh"):
                contents = contents.replace(b"\r\n", b"\n")
            add(archive, f"{root}/{name}", contents, 0o755 if name in ("d2port", "Sanctuary Unbound.sh", "Add to Steam.sh") else 0o644)
        add(archive, f"{root}/version.txt", (args.version + "\n").encode("ascii"), 0o644)
    print(archive_path)


def add(archive, name, contents, mode):
    entry = tarfile.TarInfo(name)
    entry.mode = mode
    entry.size = len(contents)
    archive.addfile(entry, io.BytesIO(contents))


if __name__ == "__main__":
    main()
