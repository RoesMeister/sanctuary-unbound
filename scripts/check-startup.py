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
            traces = []
            for role in ("host", "guest"):
                files = list(run.glob(f"lan-{role}-*.log"))
                if len(files) != 1:
                    raise SystemExit(f"Missing or duplicate LAN diagnostics for {role}")
                trace = files[0].read_text(encoding="utf-8")
                if (f"role={role} " not in trace or not trace.endswith("LAN trace end\n")
                        or trace.count("LAN tick=") != 50 or trace.count(" checkpoint=") != 2):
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
                host_opts, guest_opts = opts.copy(), opts.copy()
                (host_opts if wide == "host" else guest_opts)["D2_WINDOW_16_9"] = "1"
                host = start("host-" + case, 1, "lan-walk", D2_NET_HOST="2", **host_opts)
                time.sleep(1)
                guest = start("guest-" + case, 1, "lan-walk", D2_NET_JOIN="127.0.0.1",
                              D2_CLASSES="3", **guest_opts)
                for _, proc in (guest, host):
                    proc.wait(timeout=120)
                logs = [(run / (name + ".log")).read_text(errors="replace") for name, _ in (host, guest)]
                checks = [re.findall(r"^CHECK (\d+) ([0-9a-f]{16})", log, re.M) for log in logs]
                wide_log, narrow_log = logs if wide == "host" else logs[::-1]
                if (host[1].returncode or guest[1].returncode or checks[0] != checks[1]
                        or [int(t) for t, _ in checks[0]] != list(range(25, 2201, 25))
                        or "WALK_VIEW 1064x600" not in wide_log or "WALK_VIEW 800x600" not in narrow_log
                        or any("WALK_END" not in log for log in logs)):
                    for log in logs:
                        print(log[:480], log[-600:])
                    raise SystemExit(f"LAN walk failed ({case})")
                print(f"PASS LAN {runner} in Blood Moor ({wide} widescreen, 2200 ticks, 88 checks)")
        finally:
            for p in processes:
                if p.poll() is None:
                    p.kill()
                    p.wait()


if __name__ == "__main__":
    main()
