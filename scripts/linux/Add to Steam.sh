#!/bin/sh
set -eu
exec python3 - "$0" <<'PY'
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

TITLE = "DII: Sanctuary Unbound"
LAUNCH = "Sanctuary Unbound.sh"
LEGACY = "Diablo II Reimagined.sh"


def dialog(option, *args):
    if shutil.which("kdialog"):
        cmd = ["kdialog", "--title", TITLE, "--" + option, *args]
    elif shutil.which("zenity"):
        if option == "getopenfilename":
            cmd = ["zenity", "--file-selection", "--title=Choose Sanctuary Unbound.sh"]
        elif option == "menu":
            cmd = ["zenity", "--list", "--title=" + args[0], "--column=Steam user", *args[1::2]]
        else:
            cmd = ["zenity", "--error" if option == "error" else "--info", "--text", args[0]]
    else:
        raise RuntimeError("Run on a desktop with kdialog or zenity.")
    result = subprocess.run(cmd, stdout=subprocess.PIPE, text=True)
    if result.returncode:
        sys.exit(1)
    return result.stdout.strip()


def read_object(data, pos=0, depth=0):
    # Preserve key spelling, order, duplicate keys and raw value bytes.
    if depth > 16:
        raise ValueError("Invalid shortcut nesting")
    fields = []
    while True:
        tag = data[pos]
        pos += 1
        if tag == 8:
            return fields, pos
        end = data.index(b"\0", pos)
        key, pos = data[pos:end], end + 1
        if tag == 0:
            value, pos = read_object(data, pos, depth+1)
        elif tag == 1:
            end = data.index(b"\0", pos)
            value, pos = data[pos:end], end + 1
        elif tag in (2, 3, 4, 6, 7, 10):
            length = 8 if tag in (7, 10) else 4
            value, pos = data[pos:pos+length], pos+length
        else:
            raise ValueError("Unsupported Steam shortcut format")
        fields.append((tag, key, value))


def encode(fields):
    return b"".join(bytes([t])+k+b"\0"+(encode(v) if not t else v+b"\0" if t == 1 else v)
                    for t, k, v in fields) + b"\x08"


def get(fields, key, tag):
    return next((v for t, k, v in fields if k.lower() == key and t == tag), None)


def put(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        out.write(data)
    os.replace(out.name, path)


def install(game, config):
    launcher = (game / LAUNCH).resolve()
    if not launcher.is_file():
        launcher = (game / LEGACY).resolve()
    if not launcher.is_file() or not (game / "d2port").is_file():
        raise ValueError("Choose Sanctuary Unbound.sh in the extracted game folder.")
    artwork = game / "Steam Artwork"
    images = {suffix: (artwork / ("Library "+name+".png")).read_bytes()
              for suffix, name in [("p", "Cover"), ("", "Tile"), ("_hero", "Background"), ("_logo", "Logo")]}
    images["_icon"] = (game / "update-icon.png").read_bytes()
    path = config / "shortcuts.vdf"
    raw = path.read_bytes() if path.exists() else None
    root, end = read_object(raw) if raw else ([(0, b"shortcuts", [])], 0)
    items = get(root, b"shortcuts", 0)
    if items is None or (raw is not None and (end != len(raw) or encode(root) != raw)):
        raise ValueError("Unexpected shortcuts.vdf. Nothing was changed.")
    exe = b'"' + bytes(launcher) + b'"'
    title = TITLE.encode()
    appid = zlib.crc32(exe + title) | 0x80000000
    matches = []
    for tag, key, entry in items:
        if tag or not key.isdigit():
            raise ValueError("Unexpected Steam shortcut entry")
        target = (get(entry, b"exe", 1) or b"").strip(b'"')
        if target and Path(os.fsdecode(target)).resolve() == launcher:
            matches.append(entry)
    if len(matches) > 1:
        raise ValueError("Multiple shortcuts point to this launcher. Remove duplicates first.")
    if matches:
        entry = matches[0]
        existing = get(entry, b"appid", 2)
        if existing:
            appid, = struct.unpack("<I", existing)
    else:
        entry = [(2, key, struct.pack("<I", val)) for key, val in
                 [(b"IsHidden",0), (b"AllowDesktopConfig",1), (b"AllowOverlay",1), (b"OpenVR",0)]]
        entry.extend([(1,b"LaunchOptions",b""), (1,b"ShortcutPath",b""), (0,b"tags",[])])
        index = max((int(k) for _, k, _ in items), default=-1)+1
        items.append((0, str(index).encode(), entry))
    packed = struct.pack("<I", appid)
    if any(other is not entry and get(other,b"appid",2) == packed for _,_,other in items):
        raise ValueError("Steam shortcut ID already in use.")
    grid = config / "grid"
    files = {grid / (str(appid)+suffix+".png"): data for suffix,data in images.items()}
    fields = [(2,b"appid",packed),(1,b"AppName",title),(1,b"Exe",exe),
              (1,b"StartDir",b'"'+bytes(game)+b'"'),(1,b"icon",bytes(grid / f"{appid}_icon.png"))]
    entry[:] = fields + [f for f in entry if f[1].lower() not in {k.lower() for _,k,_ in fields}]
    files[path] = encode(root)
    if (path.read_bytes() if path.exists() else None) != raw:
        raise RuntimeError("Steam changed its shortcuts. Exit Steam and try again.")
    grid.mkdir(exist_ok=True)
    backup = Path(tempfile.mkdtemp(prefix="sanctuary-backup-", dir=config))
    for f in files:
        if f.exists():
            shutil.copy2(f, backup / f.name)
    for f, data in files.items():
        put(f, data)
    return backup


def main():
    game = Path(sys.argv[1]).resolve().parent
    if not (game / LAUNCH).is_file() and not (game / LEGACY).is_file():
        chosen = dialog("getopenfilename", str(Path.home()), "*.sh|Choose Sanctuary Unbound.sh")
        if Path(chosen).name not in (LAUNCH, LEGACY):
            raise ValueError("Select Sanctuary Unbound.sh on the SD card.")
        game = Path(chosen).resolve().parent
    locations = [".steam/root", ".local/share/Steam", ".var/app/com.valvesoftware.Steam/.local/share/Steam"]
    configs = sorted({p.resolve() for loc in locations for p in (Path.home()/loc/"userdata").glob("*/config")
                      if p.is_dir() and p.parent.name.isdigit() and int(p.parent.name)})
    if not configs:
        raise RuntimeError("Sign into Steam once, exit Steam and try again.")
    if len(configs) > 1:
        choices = [item for i,p in enumerate(configs) for item in (str(i),str(p.parent))]
        idx = int(dialog("menu", "Choose Steam account", *choices))
    else:
        idx = 0
    if subprocess.run(["pgrep","-u",str(os.getuid()),"-x","steam"]).returncode != 1:
        raise RuntimeError("Choose Steam → Exit Steam, wait for Steam to close, then run this again.")
    backup = install(game, configs[idx])
    dialog("msgbox", f"Added {TITLE} and artwork. Reopen Steam.\n\nLegion Go (SteamOS): In the game’s Properties → Controller, select Enable Steam Input explicitly.\n\nBackup: {backup}")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        dialog("error", str(exc))
        sys.exit(1)
PY
