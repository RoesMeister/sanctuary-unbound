from pathlib import Path
import sys
import tarfile
import zipfile

def check(folder, tag):
    files = {p.name for p in folder.iterdir() if p.is_file()}
    win = f"Sanctuary-Unbound-{tag}-Windows.zip"
    linux = f"Sanctuary-Unbound-{tag}-Linux-x86_64"
    missing = {win, linux + ".tar.gz"} - files
    extra = {n for n in files if "reimagined" in n.lower()}
    if missing or extra:
        raise ValueError(f"Missing desktop packages: {sorted(missing)}. Obsolete downloads: {sorted(extra)}")
    with zipfile.ZipFile(folder / win) as archive:
        archive.getinfo("Sanctuary Unbound.exe")
        windows = archive.read("Update.ps1")
    with tarfile.open(folder / (linux + ".tar.gz")) as archive:
        archive.getmember(linux + "/Sanctuary Unbound.sh")
        updater = archive.extractfile(linux + "/update.py").read()
    for script, pattern in [(windows, b"Sanctuary-Unbound-$tag-Windows.zip"),
                            (updater, b"Sanctuary-Unbound-{tag}-Linux-x86_64.tar.gz")]:
        if pattern not in script or b"reimagined" in script.lower():
            raise ValueError(f"Unexpected updater. Expected only {pattern!r}")

if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("Usage: check-desktop-release.py RELEASE_FOLDER VERSION")
    check(Path(sys.argv[1]), sys.argv[2])
    print("Desktop package names, launchers and updater names OK")
