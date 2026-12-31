"""Run against a native build with local game data. Never use real save slots."""
import argparse
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import tempfile
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("data_root", type=Path, help="directory containing data.zip or data/")
    parser.add_argument("--dll", type=Path)
    args = parser.parse_args()
    root = args.data_root.resolve()
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("D2_")}
    env["D2_SEED"] = "601"
    with tempfile.TemporaryDirectory(prefix="camp-check-") as tmp:
        run = Path(tmp)
        exe = run / args.binary.name
        shutil.copy2(args.binary, exe)
        if os.name == "nt":
            shutil.copy2(args.dll or args.binary.parent / "SDL2.dll", run / "SDL2.dll")
        if (root / "data.zip").is_file():
            try:
                os.link(root / "data.zip", run / "data.zip")
            except OSError:
                shutil.copyfile(root / "data.zip", run / "data.zip")
        elif (root / "data").is_dir():
            shutil.copytree(root / "data", run / "data")
        else:
            raise SystemExit("Missing local game data for startup checks")
        processes = []

        def start(name, players, test="startup", **options):
            saves = run / name
            saves.mkdir()
            if test in ("local-expand","lan-reconnect") or "D2_NET_HOST_DROP_IN" in options or "D2_NET_GUEST_DROP_IN" in options:
                for folder in (saves, saves / "classic-lod"):
                    folder.mkdir(exist_ok=True)
                    for i, token in enumerate(("ba","pa","so","am","ne","dz","ai"),1):
                        (folder / f"slot{i}.sav").write_text(
                            f"D2PORT-SAVE 1\nclass {token}\nlevel 1\ncharacter_name Tester{chr(64+i)}\n")
                        if test == "local-expand":
                            with (folder / f"slot{i}.sav").open("a") as save:
                                act = 3 if i == 2 else 1
                                save.write(f"inact {act}\nacttop {act}\nwaypoints 5\nden 0 0\nd1 waypoints 9\n")
            with (run / (name + ".log")).open("wb") as log:
                p = subprocess.Popen(
                    [str(exe), "--headless", "--autotest", test, "--players", str(players)],
                    cwd=run, env=dict(env, D2_SAVE_DIR=str(saves), **options),
                    stdout=log, stderr=subprocess.STDOUT,
                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            processes.append(p)
            return name, p

        def check(name, p):
            p.wait(timeout=60)
            output = (run / (name + ".log")).read_text(errors="replace")
            result = re.search(r"(?m)^START_OK ([0-9a-f]{16})", output)
            if p.returncode or not result:
                raise SystemExit(f"{name} failed ({p.returncode})\n{output[-1200:]}")
            print(f"PASS {name}")
            return result[1]

        try:
            check(*start("new-character", 1))
            check(*start("demo-akara", 2, D2_AUTOTEST_DEMO="9"))
            check(*start("local-coop", 2))
            check(*start("four-player-camera", 4, D2_WINDOW_16_9="1"))
            with socket.socket() as sock:
                sock.bind(("127.0.0.1", 0))
                port = str(sock.getsockname()[1])
            host = start("host", 2, D2_NET_HOST="3", D2_NET_PORT=port, D2_TEST_LAN_TRACE="1")
            time.sleep(1)
            guest = start("guest", 1, D2_NET_JOIN="127.0.0.1", D2_NET_PORT=port, D2_CLASSES="3", D2_TEST_LAN_TRACE="1")
            if check(*guest) != check(*host):
                raise SystemExit("LAN state mismatch")
            print("PASS LAN (2+1, 75 synchronized ticks)")
            travel_host = start("travel-host", 2, D2_ASYNC="1", D2_NET_HOST="3", D2_NET_PORT=port, D2_TEST_TRAVEL="1")
            time.sleep(1)
            travel_guest = start("travel-guest", 1, D2_NET_JOIN="127.0.0.1", D2_NET_PORT=port, D2_CLASSES="3", D2_TEST_TRAVEL="1")
            if check(*travel_guest) != check(*travel_host):
                raise SystemExit("Independent act travel state mismatch")
            print("PASS LAN independent act travel (I-V, outdoor waypoint) and reunion")
            traces = []
            for role in ("host", "guest"):
                files = list(run.glob(f"lan-{role}-*.log"))
                if len(files) != 1:
                    raise SystemExit(f"Missing or duplicate LAN diagnostics for {role}")
                trace = files[0].read_text(encoding="utf-8")
                if (f"role={role} " not in trace or not trace.endswith("LAN trace end\n")
                        or trace.count("LAN tick=") != 50 or trace.count(" checkpoint=") != 2
                        or not re.search(r"^ P1 .* act=1$", trace, re.M)):
                    raise SystemExit(f"Incomplete LAN diagnostics for {role}")
                traces.append(trace.split("LAN tick=", 1)[1])
            if traces[0] != traces[1]:
                raise SystemExit("LAN diagnostic histories differ")
            print("PASS LAN host and guest trace files")
            # Reproduce widescreen PC vs 4:3 handheld AI decisions outside camp.
            for runner, wide in (("host", "host"), ("guest", "host"), ("host", "guest")):
                case = f"{runner}-runs-{wide}-wide"
                with socket.socket() as sock:
                    sock.bind(("127.0.0.1", 0))
                    port = str(sock.getsockname()[1])
                opts = {"D2_NET_PORT": port}
                if runner == "guest":
                    opts["D2_WALK_GUEST"] = "1"
                # Different graphics settings must never change LAN simulation.
                host_opts = dict(opts, D2_ATMOSPHERE="2", D2_WEATHER_PREVIEW="3")
                guest_opts = dict(opts, D2_ATMOSPHERE="0", D2_SEED="602")
                if runner == "host" and wide == "guest":
                    host_opts.update(D2_NET_HOST_DROP_IN="2,1,100;3,2,200;4,3,300;2,4,510", D2_NET_LEAVE_LOCAL="2,450")
                    guest_opts.update(D2_NET_GUEST_DROP_IN="2,5,50;3,6,150;4,7,250;3,4,400", D2_NET_LEAVE_LOCAL="3,350")
                (host_opts if wide == "host" else guest_opts)["D2_WINDOW_16_9"] = "1"
                host = start("host-" + case, 1, "lan-walk", D2_NET_HOST="2", **host_opts)
                time.sleep(1)
                guest = start("guest-" + case, 1, "lan-walk", D2_NET_JOIN="127.0.0.1",
                              D2_CLASSES="3", **guest_opts)
                for _, proc in (guest, host):
                    proc.wait(timeout=120)
                logs = [(run / (name + ".log")).read_text(errors="replace") for name, _ in (host, guest)]
                checks = [re.findall(r"^CHECK (\d+) ([0-9a-f]{16})", log, re.M) for log in logs]
                if "D2_NET_HOST_DROP_IN" in host_opts and any(log.count("joined at tick") != 8 for log in logs):
                    raise SystemExit("Failed to expand to eight and replace two characters")
                wide_log, narrow_log = logs if wide == "host" else logs[::-1]
                if (host[1].returncode or guest[1].returncode or checks[0] != checks[1]
                        or [int(t) for t, _ in checks[0]] != list(range(25, 2201, 25))
                        or "WALK_VIEW 1064x600" not in wide_log or "WALK_VIEW 800x600" not in narrow_log
                        or any("WALK_END" not in log for log in logs)):
                    for log in logs:
                        print(log[:480], log[-600:])
                    raise SystemExit(f"LAN walk failed ({case})")
                print(f"PASS LAN {runner} in Blood Moor ({wide} widescreen, 2200 ticks, 88 checks)")
            name, local = start("expand", 2, "local-expand", D2_TEST_CAMPAIGN="1")
            if local.wait(timeout=45) or "LOCAL_EXPAND_OK" not in (run / (name+".log")).read_text(errors="replace"):
                raise SystemExit("Local 2 -> 3 -> 4 failed")
            print("PASS local 2 -> 3 -> 4")
            if "SOLO_CAMPAIGN_OK" not in (run / (name+".log")).read_text(errors="replace"):
                raise SystemExit("Guest failed to resume their own campaign")
            folder = run / name
            if (folder / "classic-lod/slot1.sav.auto1").exists():
                folder = folder / "classic-lod"
            for i, act in enumerate((5, 3, 1, 1), 1):
                for suffix in ("", ".auto1"):
                    lines = (folder / f"slot{i}.sav{suffix}").read_text().splitlines()
                    expected = [f"inact {act}", f"acttop {act}", "d1 waypoints 9", f"gold {499+i}",
                                f"exp {119+i}", "den 1 1" if i == 1 else "den 0 0",
                                "waypoints 12345" if i == 1 else "waypoints 5",
                                "diffmax 1" if i == 1 else "diffmax 0"]
                    if not all(line in lines for line in expected):
                        raise SystemExit(f"Campaign save mismatch, slot {i}{suffix}: {set(expected)-set(lines)}")
            print("PASS host campaign, guest checkpoints and solo restart")
            with socket.socket() as sock:
                sock.bind(("127.0.0.1",0))
                port = str(sock.getsockname()[1])
            _, host = start("recover-host", 1, "lan-reconnect", D2_NET_PORT=port, D2_NET_HOST="2",
                            D2_NET_HOST_DROP_IN="2,2,70", D2_TEST_END="800")
            time.sleep(1)
            opts = dict(D2_NET_PORT=port, D2_NET_JOIN="127.0.0.1", D2_NET_SLOTS="1", D2_SEED="602", D2_TEST_END="800")
            _, first = start("recover-client", 1, "lan-reconnect", **opts)
            deadline = time.monotonic()+45
            while "CHECK 125 " not in (run/"recover-client.log").read_text(errors="replace"):
                if time.monotonic()>deadline or first.poll() is not None:
                    raise SystemExit("First client did not reach tick 125")
                time.sleep(.05)
            first.kill()
            first.wait()
            time.sleep(.4)
            _, second = start("recover-return", 1, "lan-reconnect", **opts)
            if second.wait(timeout=60) or host.wait(timeout=60):
                raise SystemExit("LAN reconnect failed")
            logs = [(run/f"recover-{suffix}.log").read_text(errors="replace") for suffix in ("host","return")]
            after = re.findall(r"^CHECK \d+ \w+", logs[1], re.M)
            if (any("Travel: player 2 entered Act 5" not in log for log in logs) or
                "caught up to tick" not in logs[1] or "player 2 left" not in logs[0] or
                "player 2 (TesterA) joined" not in logs[0] or len(after)<3 or
                after != re.findall(r"^CHECK \d+ \w+", logs[0], re.M)[-len(after):]):
                raise SystemExit("Reconnected state does not match the host")
            print("PASS LAN client terminated and rejoined after host roster changed")
        finally:
            for p in processes:
                if p.poll() is None:
                    p.kill()
                    p.wait()


if __name__ == "__main__":
    main()
