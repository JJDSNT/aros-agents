#!/usr/bin/env python3
import argparse
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import tempfile
import time


CRASH = re.compile(r"Trap signal|\[UserAlert\]|task suspended|Guru Meditation|Segmentation fault", re.I)


def boot(image, stage, output, clients, options="", library=True, prepare=None, timeout=90):
    output.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="d1-", dir=output) as temporary:
        guest = Path(temporary) / "AROS"
        subprocess.run(["cp", "-a", "--reflink=auto", image, guest], check=True)
        module = guest / "Libs/agents.library"
        for bundled in (module, guest / "Libs/agentsasync.library"):
            if bundled.exists():
                raise RuntimeError(f"Use an image without {bundled.name} preinstalled")
        if library:
            shutil.copy2(stage / "Libs/agents.library", module)
        if prepare:
            prepare(guest)
        for client in clients:
            shutil.copy2(stage / "C" / client, guest / "C")
        commands = ["FailAt 21", "C:Stack 131072"]
        commands.extend(f"C:{client} >SYS:{client}.log{options}" for client in clients)
        commands.append("C:Shutdown")
        startup = guest / "S/Startup-Sequence"
        startup.unlink()
        startup.write_text("\n".join(commands) + "\n")
        bootstrap = output / "bootstrap.log"
        env = dict(os.environ)
        env.pop("DISPLAY", None)
        with bootstrap.open("wb") as log:
            process = subprocess.Popen(
                ["./boot/linux/AROSBootstrap"], cwd=guest, env=env,
                stdin=subprocess.PIPE, stdout=log, stderr=subprocess.STDOUT,
                start_new_session=True,
            )
            try:
                process.stdin.write(b"Execute S:Startup-Sequence\nEndCLI\n")
                process.stdin.close()
                deadline = time.monotonic() + timeout
                while process.poll() is None:
                    if CRASH.search(bootstrap.read_text(errors="replace")):
                        raise RuntimeError(f"Guest fault. See {bootstrap}")
                    if time.monotonic() >= deadline:
                        raise RuntimeError(f"Guest timeout. See {bootstrap}")
                    time.sleep(0.05)
            finally:
                if process.poll() is None:
                    os.killpg(process.pid, signal.SIGKILL)
                    process.wait()
                for client in clients:
                    result = guest / f"{client}.log"
                    if result.exists():
                        shutil.copy2(result, output)
        if process.returncode or CRASH.search(bootstrap.read_text(errors="replace")):
            raise RuntimeError(f"Guest exit {process.returncode}. See {bootstrap}")


def run(image, build, output, mode, library_first):
    clients = ["agentstest"]
    if mode in {"production", "metrics"}:
        clients.append("agentsdirect")
        if not library_first:
            clients.reverse()
    stage = build / ("fault" if mode == "fault" else "stage")
    options = " --metrics" if mode == "metrics" else ""
    boot(image, stage, output, clients, options,
         library=mode != "missing")
    for client in clients:
        result = output / f"{client}.log"
        body = result.read_text()
        if mode == "missing":
            expected = ["D1 mode=library", "FAIL open agents.library"]
            if body.splitlines() != expected:
                raise RuntimeError(f"Unexpected loader refusal. See {result}")
        elif not body.rstrip().endswith("D1 COMPLETE") or "FAIL " in body:
            raise RuntimeError(f"Client assertions failed. See {result}")
    print(f"D1 {mode} verified in {output}")


def main():
    parser = argparse.ArgumentParser(description="Verify D1 in a scratch hosted AROS image")
    parser.add_argument("image", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("mode", choices=["production", "metrics", "fault", "missing"])
    parser.add_argument("--library-first", action="store_true", help="reverse paired test order")
    args = parser.parse_args()
    run(args.image.resolve(), args.build.resolve(), args.output.resolve(), args.mode,
        args.library_first)


if __name__ == "__main__":
    main()
