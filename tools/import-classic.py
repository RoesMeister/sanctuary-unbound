"""Local Classic 1.14b + LoD data importer for Windows. Requires StormLib x64 (Unicode)."""
import argparse, io, re, hashlib
import soundfile as sf
import ctypes as c
import json
from pathlib import Path
import struct
import zipfile
# Use classic ZIP headers up to the format limit, including offsets above 2 GiB.
zipfile.ZIP64_LIMIT = 0xffffffff
from zipfile import ZipFile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("game", type=Path)
parser.add_argument("dll", type=Path)
parser.add_argument("out", type=Path)
# Classic DS1 map index reference (OpenDiablo2, before D2R):
# https://raw.githubusercontent.com/OpenDiablo2/OpenDiablo2/271673851a4c84a49fd4b248aa183cec6a55136a/d2core/d2records/object_lookup_record_data.go
parser.add_argument("lookup",type=Path,nargs="?")
parser.add_argument("--repair",type=Path)
parser.add_argument("--report",type=Path)
parser.add_argument("--movies",type=Path)
parser.add_argument("--existing",type=Path)
args = parser.parse_args()
if args.existing and (not args.movies or args.repair):
    parser.error("--existing requires --movies and cannot be combined with --repair")
if not args.repair and not args.existing:
    if not args.lookup:
        parser.error("Full import requires the Classic map lookup")
    raw=args.lookup.read_bytes()
    if hashlib.sha256(raw).hexdigest()!='c630729eca4851543305ba91052085cea61b9b0b7bfa03fbc7e237b12eea9b00':
        raise ValueError('Expected the Classic DS1 lookup from OpenDiablo2 commit 27167385')
    lookup={(int(a),int(i)):int(o) for a,i,o in re.findall(r'Act: (\d+), Type: d2enum.ObjectTypeItem, Id: (\d+), .*?ObjectsTxtId: (\d+),',raw.decode()) if int(i)<150}
s = c.WinDLL(str(args.dll.resolve()))
H = c.c_void_p
for k in ['SFileOpenArchive','SFileOpenFileEx','SFileReadFile','SFileHasFile']:
    getattr(s,k).restype = c.c_bool

def read(a, key):
    f = H()
    if not s.SFileOpenFileEx(a, key, 0, c.byref(f)):
        raise OSError(key)
    try:
        n = s.SFileGetFileSize(f,None)
        if not 0 <= n <= 256*1024**2:
            raise ValueError((key,n))
        b = c.create_string_buffer(n)
        r = c.c_uint()
        if n and (not s.SFileReadFile(f,b,n,c.byref(r),None) or r.value != n):
            raise OSError((key,n,r.value))
        return b.raw
    finally:
        s.SFileCloseFile(f)

def strings(buf, base):
    count, slots = struct.unpack_from('<HI',buf,2)
    for i, (slot,) in enumerate(struct.iter_unpack('<H',buf[21:21+count*2])):
        if slot >= slots:
            continue
        flags, idx, _, k, v, size = struct.unpack_from('<BHIIIH',buf,21+count*2+slot*17)
        if not flags or idx != i or not 0 < k < v <= len(buf) or v+size>len(buf):
            continue
        key = buf[k:v].split(b'\0')[0].decode('cp1252','replace')
        text = buf[v:v+size].split(b'\0')[0].decode('cp1252','replace')
        if key and key != 'x':
            yield dict(id=base+i, Key=key, enUS=text)

def classic_objects(data, lookup):
    import re
    # DS1 type 2 slots are act-specific. The later IDs address objects.txt directly.
    aliases={8:'TowerTome',26:'Gibbet',30:'InifussTree',59:'TownPortal',60:'PortalPermanent',
             149:'TaintedSunShrine',152:'SevenTombsReceptacle',193:'LamesEnsTome',
             251:'TownAct3GidBInnAltar',252:'GidBInnDecoy',255:'DiabloStart',268:'Wirt',
             342:'HellGate',354:'HoradricCubeChest',355:'HoradricScrollChest',356:'StaffOfKingsChest',
             357:'ArcaneTome',367:'BeneathTheCityLever',376:'SoulStoneForge',
             392:'DiabloSeal1',393:'DiabloSeal2',394:'DiabloSeal3',395:'DiabloSeal4',396:'DiabloSeal5',
             404:'CompellingOrb',405:'KhalimHeartChest',406:'KhalimBrainChest',407:'KhalimEyeChest',
             449:'Gate',473:'CagedWussie1',546:'AncientsAltar',547:'AncientsGateway',558:'AnyaYetAgain',
             565:'NotKiddingLastPortal',566:'ReallyTheLastPortal',
             39:'RogueBonfire',267:'Bank',119:'WaypointOutsideAct1',145:'WaypointInsideAct1',
             156:'WaypointAct2',157:'WaypointOutsideAct1',237:'WaypointAct3',238:'WaypointOutsideAct4',
             288:'WaypointCellar',323:'SewerWaypoint',324:'TravincalWaypoint',398:'WaypointAct4Town',
             402:'WaypointDesertValley',429:'WaypointExp',494:'WaypointBaal',496:'WaypointWilderness',
             511:'WaypointIceCave',539:'TempleWaypoint'}
    rows=data.decode('latin1').splitlines()
    width=len(rows[0].split('\t'))
    output=[rows[0]+'\tClass']
    classes={}
    for line in rows[1:]:
        cols=line.split('\t')
        if len(cols)<3 or not cols[2].isdigit():
            output.append(line)
            continue
        i=int(cols[2])
        cls=aliases.get(i,re.sub('[^A-Za-z0-9]','',cols[1]) or 'Obj'+str(i))
        if i not in aliases and (cls in classes.values() or cls in aliases.values()):cls+=str(i)
        classes[i]=cls
        output.append('\t'.join((cols+['']*width)[:width]+[cls]))
    preset=['Index\tAct\tObjectClass']
    for act in range(1,6):
        for slot in range(150):
            i=lookup.get((act,slot))
            if i in classes:preset.append(f'{slot}\t{act}\t{classes[i]}')
        for i,cls in classes.items():preset.append(f'{150+i}\t{act}\t{cls}')
    return [('\r\n'.join(lines)+'\r\n').encode('latin1') for lines in (output,preset)]

def sound_table(data, paths):
    lines=data.decode('latin1').splitlines()
    result=[lines[0]+'\tVolume Min\tVolume Max\tIsMusic\tIsLocal']
    for row in lines[1:]:
        cols=row.split('\t')
        if len(cols)<4:
            result.append(row)
            continue
        file=cols[2].lower().encode()
        music=int(b'data\\global\\music\\'+file in paths)
        local=int(b'data\\local\\sfx\\'+file in paths)
        cols[2]=re.sub(r'(?i)\.wav$', '.flac', cols[2])
        result.append('\t'.join(cols+[cols[3],cols[3],str(music),str(local)]))
    return '\r\n'.join(result).encode('latin1')

def convert_audio(data):
    src=io.BytesIO(data)
    dst=io.BytesIO()
    with sf.SoundFile(src) as f, sf.SoundFile(dst,'w',f.samplerate,f.channels,format='FLAC',subtype='PCM_16') as out:
        if not f.frames:
            raise ValueError("Empty audio")
        for block in f.blocks(blocksize=65536,dtype='int16'):
            out.write(block)
    return dst.getvalue()

def open_sources(archives):
    paths = set()
    for name in ('patch_d2','d2exp','d2char','d2data','d2sfx','d2speech','d2xtalk','d2xmusic','d2music'):
        a=H()
        mpq=args.game/(name+'.mpq')
        if not s.SFileOpenArchive(c.c_wchar_p(str(mpq.resolve())),0,0x100,c.byref(a)):
            raise OSError(mpq)
        archives[name]=a
        if s.SFileHasFile(a,b'(listfile)'):
            paths.update(read(a,b'(listfile)').lower().splitlines())
    return paths

def sfx_paths(archives):
    # Some Classic archives have no internal list of filenames.
    # A name is only a candidate. The bytes always come from local MPQs.
    key = b'data\\global\\excel\\sounds.txt'
    table = next((read(a,key) for a in archives.values() if s.SFileHasFile(a,key)),None)
    if not table:
        raise ValueError("Missing sounds.txt in Classic installation")
    names = {cols[2] for row in table.splitlines()[1:] if len(cols:=row.split(b'\t')) >= 3}
    names.update(Path(__file__).with_name('classic-sfx-extra.txt').read_bytes().splitlines())
    result=set()
    for name in names:
        name=name.replace(b'/',b'\\').lower()
        if not name.endswith(b'.wav') or any(part in name for part in (b'..',b':',b'\0')):
            continue
        path=b'data\\global\\sfx\\'+name
        if s.SFileHasFile(archives['d2sfx'],path):
            result.add(path)
    if len(result)<2000:
        raise ValueError(f"Only {len(result)} effects found. Check d2sfx.mpq and your English LoD installation.")
    return result

# Some Classic releases contain invalid WAV entries or placeholders in
# higher-priority MPQs. Keep the usual precedence for all readable copies.
def write_sound(archives,z,key,target,counts):
    errors=[]
    for name,a in archives.items():
        if not s.SFileHasFile(a,key):
            continue
        try:
            raw=read(a,key)
            audio=convert_audio(raw)
        except (RuntimeError,ValueError,OSError) as exc:
            reason=getattr(exc,'error_string',None) or type(exc).__name__
            errors.append(f"{name}.mpq ({reason})")
            continue
        # Do not suppress ZIP or disk errors.
        z.writestr(target,audio)
        counts[name]+=1
        if errors:
            report(f"FALLBACK {key.decode('latin1')} | {', '.join(errors)} -> {name}.mpq")
        return True
    report(f"SKIPPED {key.decode('latin1')} | {', '.join(errors) or 'not found'}")
    return False

def report(message):
    print(message.encode('ascii','backslashreplace').decode(),flush=True)
    if args.report:
        with args.report.open('a',encoding='utf8') as log:
            print(message,file=log)

def repair(archives,z,original):
    listed = open_sources(archives)
    keys = sfx_paths(archives)
    keys.update(x for x in listed if x.startswith(b'data\\global\\sfx\\') and x.endswith(b'.wav')
                and b'..' not in x and b':' not in x and b'\0' not in x and any(s.SFileHasFile(a,x) for a in archives.values()))
    with ZipFile(original) as old:
        if old.read('data/classic-lod.flag')!=b'1':
            raise ValueError('Expected an OG D2 data.zip')
        old.getinfo('data/global/excel/sounds.txt')
        known = {x.lower() for x in old.namelist()}
        missing = [(k,k.decode('latin1').replace('\\','/')[:-4]+'.flac') for k in sorted(keys)]
        missing = [(k,n) for k,n in missing if n not in known]
        report(f'{len(keys)} Classic effects found in MPQ, {len(missing)} missing from data.zip.')
        if not missing:
            raise SystemExit('No missing effects. Keep your existing data.zip.')
        import shutil
        for item in old.infolist():
            with old.open(item) as src,z.open(item.filename,'w') as dst:
                shutil.copyfileobj(src,dst,1024*1024)
        counts=dict.fromkeys(archives,0)
        restored=sum(write_sound(archives,z,k,n,counts) for k,n in missing)
        report(f"Restored {restored} of {len(missing)} effects. Skipped {len(missing)-restored}. Output contains {len(z.namelist())} files.")
        if not restored:
            raise SystemExit("No usable sounds recovered. Keep your original data.zip.")

def build(archives, z):
    paths = open_sources(archives)
    effects=sfx_paths(archives)
    paths.update(effects)
    skipped=converted=0
    for name in 'sets gamble uniqueitems itemratio itemstatcost itemtypes armor weapons misc skilldesc monstats2 monequip monlvl monprop monpreset monseq monsounds monumod superuniques automap levels lvlmaze lvlprest lvltypes lvlsub lvlwarp states properties itemstatcost itemtypes cubemain runes treasureclassex experience charstats skills hireling missiles overlay sounds soundenviron belttypes belts pettype objects objgroup'.split():
        paths.add(b'data\\global\\excel\\'+name.encode()+b'.txt')
    entries = {}
    counts = dict.fromkeys(archives,0)
    for key in sorted(paths):
        path=key.decode('latin1').replace('\\','/')
        if not path.startswith(('data/global/','data/local/')) or '..' in path or ':' in path or path.endswith(('.dll','.exe','.bin','.bat','.com')):
            continue
        if path.endswith('.wav'):
            if write_sound(archives,z,key,path[:-4]+'.flac',counts):
                converted+=int(key in effects)
            else:
                skipped+=1
            continue
        for name,a in archives.items():
            if not s.SFileHasFile(a,key):
                continue
            data=read(a,key)
            counts[name]+=1
            if path.startswith('data/local/lng/eng/') and path.endswith('.tbl'):
                base={'string.tbl':0,'patchstring.tbl':10000,'expansionstring.tbl':20000}.get(path.split('/')[-1])
                if base is not None and path.count('/')==4:
                    entries[base]=list(strings(data,base))
            if path=='data/global/excel/objects.txt':
                data,presets=classic_objects(data,lookup)
                z.writestr('data/global/excel/objpreset.txt',presets)
            if path=='data/global/excel/levels.txt':
                data=data.replace(b'Palace Cellar Level 1 \t',b'Palace Cellar Level 1\t')
            if path=='data/global/excel/sounds.txt':
                data=sound_table(data,paths)
            if path=='data/global/ui/loading/loadingscreen.dc6':
                z.writestr('data/global/ui/loading/loadingscreen_blank.dc6',data)
            z.writestr(path,data)
            break
    z.writestr("data/classic-lod.flag",b'1')
    if len(lookup)<700 or not all(entries.get(i) for i in [0,10000,20000]):
        raise ValueError('Incomplete Classic tables')
    report(f"Converted {converted} of {len(effects)} Classic effects. Skipped {skipped} audio files overall.")
    if converted < 2000:
        raise ValueError("Incomplete Classic sound archive")
    print(counts, {k:len(v) for k,v in entries.items()})
    merged={r['Key']:r for k in (0,20000,10000) for r in entries[k]}
    z.writestr('data/local/lng/strings/ui.json',json.dumps(list(merged.values()),ensure_ascii=False).encode())
    print(len(z.namelist()),'files',len(merged),'strings')

def add_movies(z,ffmpeg):
    import subprocess,tempfile
    with tempfile.TemporaryDirectory(dir=args.out.parent) as work:
        for mpq, names in [('d2video',('d2intro','act02start','act03start','act04start','act04end')),
                           ('d2xvideo',('d2x_intro','d2x_out'))]:
            a=H()
            path=args.game/(mpq+'.mpq')
            if not s.SFileOpenArchive(c.c_wchar_p(str(path.resolve())),0,0x100,c.byref(a)):
                raise OSError(path)
            try:
                for name in names:
                    stem=name+('_' if mpq=='d2xvideo' else '')
                    key=('data\\local\\video\\eng\\'+stem+'640x292.bik').encode('ascii')
                    out=Path(work)/(name+'.mpg')
                    print(f"Converting {mpq}.mpq / {key.decode()} -> {out.name}",flush=True)
                    src=Path(work)/'source.bik'
                    src.write_bytes(read(a,key))
                    subprocess.run([ffmpeg,'-nostdin','-v','error','-xerror','-i',src,
                        '-map','0:v:0','-map','0:a:0','-r','24','-c:v','mpeg1video',
                        '-q:v','3','-maxrate','12M','-bufsize','1792k','-c:a','mp2',
                        '-b:a','192k','-ac','2','-ar','44100','-f','mpeg',out],check=True)
                    z.write(out,'data/global/video/'+out.name)
                    out.unlink()
            finally:
                s.SFileCloseArchive(a)

def copy_classic(z,source):
    import shutil
    with ZipFile(source) as old:
        if old.read('data/classic-lod.flag')!=b'1':
            raise ValueError('Expected a prepared Classic + LoD data.zip')
        for item in old.infolist():
            if item.filename.lower().startswith('data/global/video/') and item.filename.lower().endswith('.mpg'):
                continue
            with old.open(item) as src,z.open(item.filename,'w') as dst:
                shutil.copyfileobj(src,dst,1024*1024)

archives={}
tmp=args.out.with_suffix('.partial')
if args.out.exists():
    raise FileExistsError(args.out)
try:
    with ZipFile(tmp,'x') as z:
        if args.existing:
            copy_classic(z,args.existing)
        elif args.repair:
            repair(archives,z,args.repair)
        else:
            build(archives,z)
        if args.movies:
            add_movies(z,args.movies.resolve())
    tmp.rename(args.out)
finally:
    for a in archives.values():
        s.SFileCloseArchive(a)
