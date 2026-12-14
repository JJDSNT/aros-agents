#!/usr/bin/env python3
"""Run native clients in a hosted AROS guest composed as an overlay.

The guest is the pair's read-only reference image plus an inputs layer
(copies of agents.library, the clients and the startup sequence) plus a
writable upper layer of this run (aros-sdk POLICY section 6). The overlay
lives in a private user and mount namespace and disappears with the run.
Kept afterwards: client logs, bootstrap log, the upper layer (everything
the guest wrote) and guest-layers.json naming each lower layer.

  run-native.py IMAGE STAGE OUTPUT MARKER CLIENT [CLIENT ...] [--options ' --x']
"""
import argparse
import ctypes
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from pathlib import Path

CRASH = re.compile(r"Trap signal|\[UserAlert\]|task suspended|Guru Meditation|Segmentation fault", re.I)
FLAG = "AGENTS_NATIVE_NAMESPACE"
libc = ctypes.CDLL(None, use_errno=True)


def enter_namespace():
    if os.environ.get(FLAG):
        return
    os.environ[FLAG] = "1"
    unshare = shutil.which("unshare")
    sys.stdout.flush()
    os.execv(unshare, [unshare, "--user", "--map-current-user", "--keep-caps", "--mount",
                       "--propagation", "private", "--", sys.executable, "-I", *sys.argv])


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def mount(lower, upper, work, merged):
    for path in (*lower, upper, work):
        if any(c in str(path) for c in ":,\\"):
            raise ValueError(f"unsupported overlay path {path}")
    options = f"lowerdir={':'.join(map(str, lower))},upperdir={upper},workdir={work},userxattr"
    if libc.mount(b"overlay", str(merged).encode(), b"overlay", 0, options.encode()) != 0:
        error = ctypes.get_errno()
        raise OSError(error, f"overlay mount: {os.strerror(error)}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("image", type=Path)
    parser.add_argument("stage", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("marker")
    parser.add_argument("clients", nargs="+")
    parser.add_argument("--options", default="")
    parser.add_argument("--no-library", action="store_true")
    parser.add_argument("--timeout", type=int, default=300)
    args = parser.parse_args()
    enter_namespace()

    image = args.image.resolve(strict=True)
    stage = args.stage.resolve(strict=True)
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=False)
    inputs, work, upper, merged = (out / ".inputs", out / ".work", out / "upper", out / ".guest")
    for path in (inputs / "Libs", inputs / "C", inputs / "S", work, upper, merged):
        path.mkdir(parents=True)
    if (image / "Libs/agents.library").exists():
        raise RuntimeError("image already contains agents.library")
    files = {}
    if not args.no_library:
        files["Libs/agents.library"] = stage / "Libs/agents.library"
    for client in args.clients:
        files[f"C/{client}"] = stage / "C" / client
    for target, source in files.items():
        shutil.copy2(source, inputs / target)
    commands = ["FailAt 21", "C:Stack 131072"]
    commands += [f"C:{client} >SYS:{client}.log{args.options}" for client in args.clients]
    commands.append("C:Shutdown")
    (inputs / "S/Startup-Sequence").write_text("\n".join(commands) + "\n")

    manifest = {
        "image": str(image),
        "pair": str(image.parent),
        "inputs": {name: {"source": str(src), "bytes": src.stat().st_size, "sha256": sha256(src)}
                   for name, src in files.items()},
        "startup": commands,
        "overlay": True,
    }
    mount([inputs, image], upper, work, merged)
    bootstrap = out / "bootstrap.log"
    failure = None
    try:
        env = dict(os.environ)
        env.pop("DISPLAY", None)
        with bootstrap.open("wb") as log:
            process = subprocess.Popen(["./boot/linux/AROSBootstrap"], cwd=merged, env=env,
                                       stdin=subprocess.PIPE, stdout=log, stderr=subprocess.STDOUT,
                                       start_new_session=True)
            process.stdin.write(b"Execute S:Startup-Sequence\nEndCLI\n")
            process.stdin.close()
            deadline = time.monotonic() + args.timeout
            while process.poll() is None:
                if CRASH.search(bootstrap.read_text(errors="replace")):
                    failure = "guest fault"
                    break
                if time.monotonic() >= deadline:
                    failure = "guest timeout"
                    break
                time.sleep(0.05)
            if process.poll() is None:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
        manifest["returncode"] = process.returncode
        for client in args.clients:
            log = merged / f"{client}.log"
            if log.exists():
                shutil.copy2(log, out / f"{client}.log")
    finally:
        if libc.umount2(str(merged).encode(), 0) != 0:
            print(f"unmount failed: {os.strerror(ctypes.get_errno())}", file=sys.stderr)
        else:
            shutil.rmtree(inputs)
            shutil.rmtree(work, ignore_errors=True)
            merged.rmdir()
        (out / "guest-layers.json").write_text(json.dumps(manifest, indent=2) + "\n")

    if failure is None and CRASH.search(bootstrap.read_text(errors="replace")):
        failure = "guest fault"
    for client in args.clients:
        log = out / f"{client}.log"
        body = log.read_text(errors="replace") if log.exists() else ""
        if failure is None and (not body.rstrip().endswith(args.marker) or "FAIL " in body):
            failure = f"{client} did not reach {args.marker}"
    if failure:
        print(f"FAIL {failure}; see {out}")
        return 1
    print(f"PASS {' '.join(args.clients)} ({args.marker}) in {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
