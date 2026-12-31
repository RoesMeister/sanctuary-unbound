"""Prepare a private OG D2 archive on Windows. Run from a writable PC folder."""
import hashlib, io, os, shutil, struct, subprocess, sys, tempfile, urllib.request, zipfile
from pathlib import Path

def fetch(url, digest):
    print("Getting", url, flush=True)
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent":"SanctuaryUnbound/0.604"}), timeout=90) as r:
        data = r.read()
    if hashlib.sha256(data).hexdigest() != digest:
        raise SystemExit("Unexpected download. Stopping before import.")
    return data

if sys.platform != "win32" or struct.calcsize("P") != 8 or sys.version_info[:2] != (3,12):
    sys.exit("Use Python 3.12 for Windows x64.")
base = Path(__file__).resolve().parent
import argparse
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("game",nargs="?",type=Path)
parser.add_argument("--repair",type=Path,metavar="DATA.ZIP")
parser.add_argument("--movies",type=Path,metavar="FFMPEG.EXE")
parser.add_argument("--existing",type=Path,metavar="CLASSIC.ZIP")
args=parser.parse_args()
if args.movies and not args.movies.is_file():
    parser.error("Provide the path to ffmpeg.exe after --movies")
if args.existing and not args.movies:
    parser.error("--existing requires --movies")
if args.repair and args.movies:
    parser.error("Finish audio repair first, then use --existing with --movies")
required = "patch_d2 d2exp d2char d2data d2sfx d2speech d2xtalk d2xmusic d2music".split()
if args.movies:
    if args.existing:
        required=[]
    required+=["d2video","d2xvideo"]
folders = [args.game] if args.game else list(dict.fromkeys(
    Path(os.environ[var])/"Diablo II" for var in ("ProgramFiles(x86)","ProgramFiles","ProgramW6432") if os.environ.get(var)))
valid = [f for f in folders if all((f/(name+".mpq")).is_file() for name in required)]
if len(valid)!=1:
    sys.exit('Specify one complete installation as a quoted folder path. Checked '+', '.join(map(str,folders)))
game = valid[0].resolve()
print("Using",game,flush=True)
if args.repair:
    with zipfile.ZipFile(args.repair) as old:
        if "data/classic-lod.flag" not in old.namelist():
            sys.exit("This patch requires an OG D2 data.zip.")
dest = base/("WithMovies" if args.existing else "Patched" if args.repair else ".")/"data.zip"
if dest.exists():
    sys.exit(f"Output already exists. Move {dest} to a safe place before running again.")
if args.movies and shutil.disk_usage(base).free < 5*1024**3:
    sys.exit("Free at least 5 GiB for the Classic movie conversion.")
if shutil.disk_usage(base).free < 3*1024**3:
    sys.exit("Free at least 3 GiB on the PC drive first.")
with tempfile.TemporaryDirectory(dir=base) as scratch:
    tmp = Path(scratch)
    storm = fetch("https://github.com/ladislav-zezula/StormLib/releases/download/v9.40/stormlib_dll.zip",
                  "b2c9635e7b63edee1bd7c82e7dc180d739f3accb2b8994804c7774e464ce89ae")
    dll = zipfile.ZipFile(io.BytesIO(storm)).read("x64/StormLib.dll")
    if hashlib.sha256(dll).hexdigest() != "93321f6f030be5d7d79eb4cbf433d6ef7e83ce20d47d8963717f207d54afbe16":
        sys.exit("Unexpected StormLib DLL.")
    (tmp/"StormLib.dll").write_bytes(dll)
    if not args.repair and not args.existing:
        (tmp/"lookup.go").write_bytes(fetch("https://raw.githubusercontent.com/OpenDiablo2/OpenDiablo2/271673851a4c84a49fd4b248aa183cec6a55136a/d2core/d2records/object_lookup_record_data.go",
                                           "c630729eca4851543305ba91052085cea61b9b0b7bfa03fbc7e237b12eea9b00"))
    subprocess.run([sys.executable,"-m","pip","install","--disable-pip-version-check","--no-input","--only-binary=:all:","--target",str(tmp/"libs"),"soundfile>=0.12,<1","numpy>=1.26,<3"],check=True)
    print("Reading local MPQs and converting audio. This can take several minutes.",flush=True)
    archive = tmp/"data.zip"
    options = ["--repair",args.repair.resolve()] if args.repair else [tmp/"lookup.go"]
    if args.existing:
        options=["--existing",args.existing.resolve()]
    if args.movies:
        options.extend(["--movies",args.movies.resolve()])
    report=base/"Audio-Report.txt"
    if not args.existing:
        report.write_text("OG Audio Patch 3\n",encoding="utf8")
        print("Audio diagnostics:",report,flush=True)
        options.extend(["--report",report])
    subprocess.run([sys.executable,"-u",base/"import-classic.py",game,tmp/"StormLib.dll",archive,*options],env=dict(os.environ,PYTHONPATH=str(tmp/"libs"),PYTHONNOUSERSITE="1"),check=True)
    with zipfile.ZipFile(archive) as z:
        if z.read("data/classic-lod.flag")!=b"1" or z.testzip() is not None:
            sys.exit("Archive verification failed.")
        for name in ("global/palette/act1/pal.dat","global/excel/levels.txt","local/lng/strings/ui.json"):
            z.getinfo("data/"+name)
    dest.parent.mkdir(exist_ok=True)
    archive.rename(dest)
print("Ready. Copy this file without unpacking it to the game folder (ports/sanctuaryunbound/ on PortMaster):",dest)
