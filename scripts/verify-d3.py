#!/usr/bin/env python3
import argparse
import importlib.util
from pathlib import Path
import re
import shutil
import sys


def main():
    parser = argparse.ArgumentParser(description="Verify D3 in a scratch hosted x86_64 AROS image")
    parser.add_argument("image", type=Path)
    parser.add_argument("stage", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("mode", choices=["absent", "integrated-absent", "probe", "generation",
                                         "adaptive", "direct-gen", "direct-snn", "held-gen",
                                         "submit-fault", "no-language"])
    parser.add_argument("--inference", type=Path)
    parser.add_argument("--model", type=Path)
    parser.add_argument("--memory", type=int)
    args = parser.parse_args()
    if args.mode not in {"absent", "integrated-absent"} and (
            not args.inference or (args.mode not in {"probe", "no-language"} and not args.model)):
        parser.error("inference library and model are required")
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("hosted", Path(__file__).with_name("verify-d1.py"))
    runner = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(runner)

    def prepare(guest):
        module = guest / "Libs/inference.library"
        if module.exists():
            raise RuntimeError("Use a guest without a preinstalled inference.library")
        if args.mode not in {"absent", "integrated-absent"}:
            shutil.copy2(args.inference, module)
            if args.model:
                shutil.copy2(args.model, guest / "d3.model")
        if args.mode in {"probe", "absent"}:
            shutil.copy2(args.stage / "Libs/d3probe.library", guest / "Libs")
        if args.memory:
            path = guest / "boot/linux/AROSBootstrap.conf"
            config = re.sub(r"^memory\s+.*\n", "", path.read_text(), flags=re.M)
            path.unlink()
            path.write_text(f"memory {args.memory}\n" + config)

    client = "d3probe" if args.mode in {"probe", "absent"} else "d3test"
    runner.boot(args.image.resolve(), args.stage.resolve(), args.output.resolve(), [client],
                options=f" {args.mode}", prepare=prepare, timeout=150)
    result = args.output / f"{client}.log"
    body = result.read_text()
    if not body.rstrip().endswith("D3 COMPLETE") or "FAIL " in body:
        raise RuntimeError(f"Verification failed. See {result}")
    print(f"D3 {args.mode} verified in {args.output}")


if __name__ == "__main__":
    main()
