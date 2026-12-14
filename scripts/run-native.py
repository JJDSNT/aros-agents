#!/usr/bin/env python3
"""Run native clients in a hosted AROS guest composed as an overlay.

The guest is the pair's read-only reference image plus an inputs layer
(copies of agents.library, the clients and the startup sequence) plus a
writable upper layer of this run (aros-sdk POLICY section 6). The overlay
lives in a private user and mount namespace and disappears with the run.
Kept afterwards: client logs, bootstrap log, the upper layer (everything
the guest wrote) and guest-layers.json naming each lower layer.

  run-native.py IMAGE STAGE OUTPUT MARKER CLIENT [CLIENT ...] [--options ' --x']
      [--copy GUEST=HOST] [--bind GUEST=HOST] [--memory MIB]

--copy adds a small file to the inputs layer. --bind exposes a large shared
file (a model, a prebuilt module) read-only at GUEST by a bind mount over a
placeholder, so it is neither copied nor hard-linked (POLICY 6.2, 6.3).
--memory sets the guest RAM through a copy of AROSBootstrap.conf.
--script FILE replaces the client commands with FILE's lines (clients are
still staged in C:); logs the guest writes to SYS:out/ are kept, and each
--expect LOG=TEXT must find TEXT in out/LOG.
--net adds a private network namespace with a tap link (aros0,
192.168.166.1/24, guest 192.168.166.2) and an AROSTCP interface line in the
inputs layer, as aros-mcp's hosted runner does; no host interface or port.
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
    net = ["--net"] if "--net" in sys.argv else []
    os.execv(unshare, [unshare, "--user", "--map-current-user", "--keep-caps", "--mount", *net,
                       "--propagation", "private", "--", sys.executable, "-I", *sys.argv])


def network(image, inputs):
    for command in (["ip", "tuntap", "add", "dev", "aros0", "mode", "tap"],
                    ["ip", "addr", "add", "192.168.166.1/24", "dev", "aros0"],
                    ["ip", "link", "set", "aros0", "up"], ["ip", "link", "set", "lo", "up"],
                    ["ip", "route", "add", "224.0.0.0/4", "dev", "aros0"]):
        subprocess.run(command, check=True)
    name = "System/Network/AROSTCP/db/interfaces"
    (inputs / name).parent.mkdir(parents=True, exist_ok=True)
    (inputs / name).write_text((image / name).read_text() +
                               "\neth0 DEV=DEVS:Networks/tap.device UNIT=0 IP=192.168.166.2 "
                               "NETMASK=255.255.255.0 UP\n")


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


MS_RDONLY, MS_REMOUNT, MS_BIND = 1, 32, 4096


def bind(source, target):
    if libc.mount(str(source).encode(), str(target).encode(), None, MS_BIND, None) != 0 or \
            libc.mount(None, str(target).encode(), None, MS_REMOUNT | MS_BIND | MS_RDONLY, None) != 0:
        error = ctypes.get_errno()
        raise OSError(error, f"bind {source}: {os.strerror(error)}")


def pairs(values):
    result = {}
    for value in values:
        guest, _, host = value.partition("=")
        if not guest or not host or guest.startswith("/") or ".." in guest.split("/"):
            raise ValueError(f"expected GUEST=HOST, got {value}")
        result[guest] = Path(host).resolve(strict=True)
    return result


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
    parser.add_argument("--copy", action="append", default=[])
    parser.add_argument("--bind", action="append", default=[])
    parser.add_argument("--memory", type=int)
    parser.add_argument("--script", type=Path)
    parser.add_argument("--expect", action="append", default=[])
    parser.add_argument("--net", action="store_true")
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
    files.update(pairs(args.copy))
    binds = pairs(args.bind)
    for target, source in files.items():
        (inputs / target).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, inputs / target)
    for target in binds:
        (inputs / target).parent.mkdir(parents=True, exist_ok=True)
        (inputs / target).touch()
    if args.memory:
        conf = (image / "boot/linux/AROSBootstrap.conf").read_text()
        conf = re.sub(r"^memory\s+.*\n", "", conf, flags=re.M)
        (inputs / "boot/linux").mkdir(parents=True, exist_ok=True)
        (inputs / "boot/linux/AROSBootstrap.conf").write_text(f"memory {args.memory}\n" + conf)
    if args.net:
        network(image, inputs)
    commands = ["FailAt 21", "C:Stack 131072"]
    if args.script:
        commands += ["MakeDir SYS:out"] + args.script.read_text().splitlines()
    else:
        commands += [f"C:{client} >SYS:{client}.log{args.options}" for client in args.clients]
    commands.append("C:Shutdown")
    sequence = "\n".join(commands) + "\n"
    if args.net:
        # Networking needs the image's own startup (assigns, ENV:, paths);
        # run it without the Wanderer block, which needs a display.
        own = (image / "S/Startup-Sequence").read_text()
        own = own[:own.index('If EXISTS "WANDERER:Wanderer"')]
        sequence = own + "\n" + sequence
    (inputs / "S/Startup-Sequence").write_text(sequence)

    manifest = {
        "image": str(image),
        "pair": str(image.parent),
        "inputs": {name: {"source": str(src), "bytes": src.stat().st_size, "sha256": sha256(src)}
                   for name, src in files.items()},
        "bound_read_only": {name: {"source": str(src), "bytes": src.stat().st_size, "sha256": sha256(src)}
                            for name, src in binds.items()},
        "memory_mib": args.memory,
        "startup": commands,
        "overlay": True,
    }
    mount([inputs, image], upper, work, merged)
    bootstrap = out / "bootstrap.log"
    failure = None
    bound = []
    try:
        for target, source in binds.items():
            bind(source, merged / target)
            bound.append(merged / target)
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
        if (merged / "out").is_dir():
            shutil.copytree(merged / "out", out / "out")
    finally:
        for target in reversed(bound):
            libc.umount2(str(target).encode(), 0)
        if libc.umount2(str(merged).encode(), 0) != 0:
            print(f"unmount failed: {os.strerror(ctypes.get_errno())}", file=sys.stderr)
        else:
            shutil.rmtree(inputs)
            shutil.rmtree(work, ignore_errors=True)
            merged.rmdir()
        (out / "guest-layers.json").write_text(json.dumps(manifest, indent=2) + "\n")

    if failure is None and CRASH.search(bootstrap.read_text(errors="replace")):
        failure = "guest fault"
    for client in [] if args.script else args.clients:
        log = out / f"{client}.log"
        body = log.read_text(errors="replace") if log.exists() else ""
        if failure is None and (not body.rstrip().endswith(args.marker) or "FAIL " in body):
            failure = f"{client} did not reach {args.marker}"
    for name, _, text in (value.partition("=") for value in args.expect):
        log = out / "out" / name
        body = log.read_text(errors="replace") if log.exists() else ""
        if failure is None and text.replace("\\n", "\n") not in body:
            failure = f"out/{name} lacks {text!r}"
    if failure:
        print(f"FAIL {failure}; see {out}")
        return 1
    print(f"PASS {' '.join(args.clients)} ({args.marker}) in {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
