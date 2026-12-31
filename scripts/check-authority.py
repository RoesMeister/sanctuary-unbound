"""Run two local processes using separate data archives and disposable profiles."""
import argparse, os, shutil, socket, subprocess, tempfile, time
from pathlib import Path

def run(host, guest):
    env = {k:v for k,v in os.environ.items() if not k.startswith('D2_')}
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0))
        env.update(D2_NET_PORT=str(sock.getsockname()[1]), D2_SEED='601')
    ps, logs = [], []
    try:
        for i, folder in enumerate((host,guest)):
            profile = folder / ('guest' if i else 'host')
            profile.mkdir()
            opts = dict(D2_NET_JOIN='127.0.0.1',D2_CLASSES='3') if i else dict(D2_NET_HOST='2')
            log = profile/'trace.txt'
            logs.append(log)
            with log.open('wb') as out:
                ps.append(subprocess.Popen([folder/args.exe.name,'--headless','--players','1','--autotest','lan-authority'],
                          cwd=folder,env=dict(env,D2_SAVE_DIR=str(profile),**opts),stdout=out,stderr=subprocess.STDOUT))
            if not i:
                time.sleep(1)
        for p in ps:
            p.wait(timeout=55)
        traces = []
        for p,log in zip(ps,logs):
            data=log.read_bytes().splitlines()
            frames=[x for x in data if x.startswith(b'AUTH ')]
            print(log.parent.parent.name,log.parent.name,p.returncode,len(frames),[x[:110] for x in data if not x.startswith(b'AUTH ')][-4:])
            traces.append(frames)
        assert not any(p.returncode for p in ps)
        assert len(traces[0])==800 and traces[0]==traces[1]
        rows=[f.split() for f in traces[0]]
        assert all(int(r[1])==i for i,r in enumerate(rows))
        assert rows[0][7].split(b',')[:2]!=rows[30][7].split(b',')[:2], 'guest did not move'
        assert len({r[6].split(b',')[-1] for r in rows})>1, 'host never left town'
        assert any(b'fallen' in f.lower() or b'zombie' in f.lower() for f in traces[0]), 'no monsters'
        print('PASS',host.name,guest.name,'800 matching snapshots, guest input and host zone transition, peak units',max(int(r[4]) for r in rows))
    finally:
        for p in ps:
            if p.poll() is None:
                p.kill()
                p.wait()

parser=argparse.ArgumentParser(description=__doc__)
for name in ['exe','classic','d2r']:
    parser.add_argument(name,type=Path)
args=parser.parse_args()
with tempfile.TemporaryDirectory(dir=args.exe.resolve().parent) as tmp:
    classic, modern=Path(tmp)/'Classic',Path(tmp)/'D2R'
    for folder,src in [(classic,args.classic),(modern,args.d2r)]:
        folder.mkdir()
        shutil.copy2(args.exe,folder)
        if os.name=='nt':
            shutil.copy2(args.exe.parent/'SDL2.dll',folder)
        try:
            os.link(src/'data.zip',folder/'data.zip')
        except OSError:
            shutil.copyfile(src/'data.zip',folder/'data.zip')
    run(classic,modern)
    run(modern,classic)
