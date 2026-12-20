#!/usr/bin/env python3
"""Opt-in GitHub release updater for the portable Linux Desktop installation."""
import fcntl
import hashlib
import json
import locale
import os
from pathlib import Path
import re
import shutil
import sys
import tarfile
import tempfile
import time
from urllib.request import Request, urlopen

REPOS = ("RoesMeister/sanctuary-unbound",)
INSTALL_DIR = Path(__file__).resolve().parent
FILES = {
    "d2port": 0o755,
    "Sanctuary Unbound.sh": 0o755,
    "update.py": 0o644,
    "UpdateMessages.json": 0o644,
    "update-icon.png": 0o644,
    "version.txt": 0o644,
}
MAX_ARCHIVE = 128 * 1024 * 1024
MAX_FILE = 64 * 1024 * 1024


def version(tag):
    match = re.fullmatch(r"v(\d{1,4})\.(\d{1,4})(?:\.(\d{1,4}))?(?:[-.](?:test|beta|rc)[.-]?(\d{1,4}))?", tag or "")
    if match:
        major, minor, patch, test = match.groups()
        return int(major), int(minor), int(patch or 0), int(test) if test else 10000
    return None


def request(url, timeout):
    headers = {"User-Agent": "D2Port-Linux-Update", "Accept": "application/vnd.github+json"}
    return urlopen(Request(url, headers=headers), timeout=timeout)


def find_update(current, include_tests):
    # The repository ID stays the same across the Sanctuary Unbound rename.
    with request("https://api.github.com/repositories/1496024173/releases?per_page=30", 6) as response:
        releases = json.load(response)
    if not isinstance(releases, list):
        return None
    candidates = []
    for release in releases:
        tag = release.get("tag_name")
        target = version(tag)
        if (not target or target <= current or release.get("draft") or
                (not include_tests and (release.get("prerelease") or target[3] < 10000))):
            continue
        name = f"Sanctuary-Unbound-{tag}-Linux-x86_64.tar.gz"
        urls = tuple(f"https://github.com/{repo}/releases/download/{tag}/{name}" for repo in REPOS)
        for asset in release.get("assets", []):
            size = asset.get("size", 0)
            if (asset.get("name") == name and asset.get("state") == "uploaded" and
                    isinstance(size, int) and 0 < size <= MAX_ARCHIVE and
                    re.fullmatch(r"sha256:[0-9a-f]{64}", asset.get("digest") or "") and
                    asset.get("browser_download_url") in urls):
                candidates.append((target, tag, asset))
                break
    return max(candidates, key=lambda item: item[0], default=None)


def download(asset, destination):
    digest = hashlib.sha256()
    remaining = asset["size"]
    with request(asset["browser_download_url"], 20) as response, destination.open("wb") as output:
        if not response.geturl().startswith("https://"):
            raise ValueError("Non-HTTPS release download")
        while chunk := response.read(64 * 1024):
            remaining -= len(chunk)
            if remaining < 0:
                raise ValueError("Release download exceeds declared size")
            digest.update(chunk)
            output.write(chunk)
    if remaining or f"sha256:{digest.hexdigest()}" != asset["digest"]:
        raise ValueError("Release archive did not match GitHub metadata")


def stage(archive, tag, directory):
    # Read only the managed files. Archive paths and symlinks never become local paths.
    prefix = f"Sanctuary-Unbound-{tag}-Linux-x86_64/"
    found = set()
    with tarfile.open(archive, "r|gz") as package:
        for entry in package:
            if not entry.name.startswith(prefix):
                continue
            name = entry.name[len(prefix):]
            if name not in FILES:
                continue
            if name in found or not entry.isfile() or not 0 < entry.size <= MAX_FILE:
                raise ValueError(f"Invalid release file: {name}")
            with package.extractfile(entry) as source, (directory / name).open("wb") as output:
                shutil.copyfileobj(source, output)
            (directory / name).chmod(FILES[name])
            found.add(name)
    if found != FILES.keys() or (directory / "version.txt").read_text(encoding="ascii").strip() != tag:
        raise ValueError("Incomplete package or incorrect package version")


def install(directory, backup):
    # Keep every previous file until the final version marker has been replaced.
    backup.mkdir()
    changed = []
    try:
        for name in FILES:
            target = INSTALL_DIR / name
            if target.is_symlink() or (target.exists() and not target.is_file()):
                raise ValueError(f"Unexpected installation path: {name}")
            if target.exists():
                shutil.copy2(target, backup / name)
            os.replace(directory / name, target)
            changed.append(name)
    except Exception:
        for name in reversed(changed):
            previous = backup / name
            if previous.exists():
                os.replace(previous, INSTALL_DIR / name)
            else:
                (INSTALL_DIR / name).unlink()
        raise


def game_identity(pid):
    try:
        process = Path(f"/proc/{pid}")
        if (process / "exe").readlink().resolve() == INSTALL_DIR / "d2port":
            return (process / "stat").read_text().rsplit(")", 1)[1].split()[19]
    except OSError:
        pass
    return None


def strings():
    messages = json.loads((INSTALL_DIR / "UpdateMessages.json").read_text(encoding="utf-8"))
    language = locale.getlocale()[0] or "en"
    language = language.replace("_", "-")
    return messages.get(language) or messages.get(language.split("-")[0]) or messages["en"]


def dialog(message, buttons, heading, labels):
    import tkinter as tk

    gold, ink, panel, paper = "#e1bc76", "#121114", "#201d21", "#ebe6db"
    window = tk.Tk()
    window.withdraw()
    window.overrideredirect(True)
    window.attributes("-topmost", True)
    window.configure(bg=gold)
    selected = None

    def close(value=None):
        nonlocal selected
        selected = value
        window.destroy()

    frame = tk.Frame(window, bg=ink)
    frame.pack(fill="both", expand=True, padx=2, pady=2)
    header = tk.Frame(frame, bg=panel)
    header.pack(fill="x")
    picture = tk.PhotoImage(file=str(INSTALL_DIR / "update-icon.png"))
    window.iconphoto(True, picture)
    badge = tk.Label(header, image=picture, bg=panel)
    badge.pack(side="left", padx=(24, 16), pady=22)
    title = tk.Label(header, text=heading, bg=panel, fg=gold, font=("sans-serif", 19, "bold"))
    title.pack(side="left", pady=22)
    close_button = tk.Button(header, text="×", command=close, bg=ink, fg=gold,
                             activebackground=panel, activeforeground=gold, relief="flat",
                             highlightbackground=gold, highlightthickness=1)
    close_button.pack(side="right", padx=16, pady=12)
    tk.Frame(frame, bg=gold, height=2).pack(fill="x")
    width = min(512, window.winfo_screenwidth() - 92)
    body = tk.Label(frame, text=message, bg=ink, fg=paper, font=("sans-serif", 11),
                    justify="left", anchor="w", wraplength=width)
    body.pack(fill="x", padx=24, pady=(20, 12))
    actions = tk.Frame(frame, bg=ink)
    actions.pack(fill="x", padx=24, pady=(0, 20))
    default = close_button
    for text, value, primary in buttons:
        button = tk.Button(actions, text=text, command=lambda value=value: close(value),
                           bg=gold if primary else panel, fg=ink if primary else paper,
                           activebackground=gold, activeforeground=ink, relief="flat",
                           padx=14, pady=7, highlightbackground=gold, highlightthickness=1)
        button.pack(side="right", padx=(6, 0))
        if value is not True:
            default = button

    def grab(event):
        window.drag_offset = (event.x_root - window.winfo_x(), event.y_root - window.winfo_y())

    def move(event):
        x, y = window.drag_offset
        window.geometry(f"+{max(0, event.x_root - x)}+{max(0, event.y_root - y)}")

    for surface in (header, title, badge):
        surface.bind("<ButtonPress-1>", grab)
        surface.bind("<B1-Motion>", move)
    window.bind("<Escape>", lambda _: close())
    window.bind("<Return>", lambda _: default.invoke())
    window.protocol("WM_DELETE_WINDOW", close)
    window.update_idletasks()
    x = max(0, (window.winfo_screenwidth() - window.winfo_reqwidth()) // 2)
    y = max(0, (window.winfo_screenheight() - window.winfo_reqheight()) // 2)
    window.geometry(f"+{x}+{y}")
    window.deiconify()
    default.focus_set()
    window.mainloop()
    return selected


def main(args):
    caption = "Sanctuary Unbound"
    approved = False
    labels = None
    work = None
    recovering = False
    try:
        labels = strings()
        test_option = INSTALL_DIR / "include-test-updates"
        with (INSTALL_DIR / ".desktop-update.lock").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            if args == ["--settings"]:
                state = labels[5 if test_option.exists() else 6]
                result = dialog(labels[0].format(state),
                                [(labels[10], True, True), (labels[11], False, False),
                                 (labels[12], None, False)], caption, labels)
                if result is True:
                    test_option.touch()
                elif result is False:
                    test_option.unlink(missing_ok=True)
                return
            current_tag = (INSTALL_DIR / "version.txt").read_text(encoding="ascii").strip()
            current = version(current_tag)
            if len(args) != 1 or not current:
                return
            pid = int(args[0])
            update = find_update(current, test_option.exists())
            identity = game_identity(pid)
            if not update or not identity:
                return
            _, tag, asset = update
            if dialog(labels[1].format(current_tag, tag),
                      [(labels[7], True, True), (labels[8], False, False)],
                      f"{current_tag} → {tag}", labels) is not True:
                return
            approved = True
            work = Path(tempfile.mkdtemp(prefix=".update-", dir=INSTALL_DIR))
            archive = work / "release.tar.gz"
            download(asset, archive)
            incoming = work / "incoming"
            incoming.mkdir()
            stage(archive, tag, incoming)
            if game_identity(pid) == identity:
                dialog(labels[2], [(labels[9], None, True)], caption, labels)
            while game_identity(pid) == identity:
                time.sleep(0.5)
            recovering = True
            install(incoming, work / "previous")
            recovering = False
            dialog(labels[3].format(tag), [(labels[9], None, True)], caption, labels)
    except Exception:
        if approved and labels:
            try:
                dialog(labels[4], [(labels[9], None, True)], caption, labels)
            except Exception:
                pass
    finally:
        if work and not recovering:
            shutil.rmtree(work)


if __name__ == "__main__":
    main(sys.argv[1:])
