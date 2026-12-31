# Sanctuary Unbound | Classic setup

Use this package with your own **English Diablo II and Lord of Destruction** installation. The tested version is **1.14b** on Windows x64. Other patches and languages are unverified. The base game alone is insufficient. No Resurrected files are needed.

## 1. Prepare the PC

1. Close Diablo II. Leave your original installation intact. Find the folder containing the MPQ files in File Explorer. The importer checks both `C:\Program Files (x86)\Diablo II` and `C:\Program Files\Diablo II`. If you need the original installers, check your [Battle.net account](https://account.battle.net/games).
2. Check for all nine files. Windows may hide the .mpq extension.

       patch_d2.mpq  d2exp.mpq    d2char.mpq
       d2data.mpq    d2sfx.mpq    d2speech.mpq
       d2xtalk.mpq   d2xmusic.mpq d2music.mpq

3. Install [Python 3.12.10 for Windows (64-bit)](https://www.python.org/downloads/release/python-31210/) with pip and the Python launcher enabled. An existing Windows x64 Python 3.12 installation with pip also works.
4. Download the [Classic preparation tools](https://github.com/RoesMeister/sanctuary-unbound/releases/download/v0.604/Sanctuary-Unbound-v0.604-Classic-Tools.zip) and choose **Extract All**. Use a writable folder with at least 3 GiB free, or 5 GiB with movies. You also need the regular game download for your platform. Keep Classic and Resurrected in separate game folders.

## 2. Create your archive

Open the folder containing `prepare.py`, `import-classic.py` and `classic-sfx-extra.txt`. Type `cmd` in the Explorer address bar and press Enter. The tool uses the internet for StormLib, Python audio libraries and the OpenDiablo2 object lookup. Game files come from your local installation.

Run `py -3.12 prepare.py` for automatic detection. If your game is elsewhere or you have multiple copies, specify the folder containing your MPQs. Replace the example path with your own.

```bat
py -3.12 prepare.py "D:\Games\Diablo II"
```

Wait for **Ready**. The output is `data.zip` beside the script. Keep the ZIP intact. If you have audio problems, check `Audio-Report.txt`. Use a fresh output folder when repeating the import.

## 3. Optional original movies

Check that `d2video.mpq` and `d2xvideo.mpq` are present. Install [FFmpeg](https://ffmpeg.org/download.html) and replace both paths below. To include movies during the first import, run this instead of step 2's command.

```bat
py -3.12 prepare.py "D:\Games\Diablo II" --movies "C:\Tools\ffmpeg\bin\ffmpeg.exe"
```

To add movies to an existing Classic archive, run the following in the folder containing your prepared archive. Copy the new `WithMovies\data.zip` to your device.

```bat
py -3.12 prepare.py "D:\Games\Diablo II" --existing "data.zip" --movies "C:\Tools\ffmpeg\bin\ffmpeg.exe"
```

## 4. Install and check

- **Windows or Linux** — Put `data.zip` beside the game executable.
- **PortMaster** — Extract `sanctuaryunbound.zip` to your ports folder, then copy your archive to `ports/sanctuaryunbound/data.zip`.
- **Raspberry Pi** — Copy it to `ports/sanctuaryunboundpi/data.zip`.
- **Android** — Use the app's initial data import. Keep your existing installation if you already imported Resurrected. Uninstalling clears private saves.

Check for **Classic** beside the main menu version. Back up all of `save/` before updating. Classic characters and shared stashes live under `save/classic-lod/`. Original .d2s saves are not supported. Never mix loose Resurrected files into this installation.

Classic includes the seven expansion classes and the original campfire selection. It excludes the Warlock, Terror Zones and Resurrected-only modes, runes, runewords and items. Choose **Language** in the main menu for interface text. The importer targets English tables and movies. Other languages and patches need testing. For LAN, use Classic on every device with the same game version.
