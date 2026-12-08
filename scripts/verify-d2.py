#!/usr/bin/env python3
import argparse
import importlib.util
from pathlib import Path
import sys


def main():
    parser = argparse.ArgumentParser(description="Run D2 checks in a scratch hosted AROS image")
    parser.add_argument("image", type=Path)
    parser.add_argument("stage", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("mode", choices=["probe", "production", "fault", "stall", "metrics",
                                         "oracles", "module"])
    args = parser.parse_args()
    spec = importlib.util.spec_from_file_location("hosted_d1", Path(__file__).with_name("verify-d1.py"))
    runner = importlib.util.module_from_spec(spec)
    sys.dont_write_bytecode = True
    spec.loader.exec_module(runner)
    clients = {
        "probe": ["d2probe"],
        "production": ["d2direct", "d2test"],
        "fault": ["d2fault"],
        "stall": ["d2test"],
        "metrics": ["d2test", "d2direct"],
        "oracles": ["d2test"],
        "module": ["d2test"],
    }[args.mode]
    libraries = () if args.mode == "probe" else ("agentsasync.library",)
    if args.mode in {"production", "oracles"}:
        libraries += ("agents.library",)
    options = f" --{args.mode}" if args.mode in {"stall", "metrics", "oracles", "module"} else ""
    runner.boot(args.image.resolve(), args.stage.resolve(), args.output.resolve(), clients,
                options=options,
                libraries=libraries)
    for client in clients:
        path = args.output / f"{client}.log"
        result = path.read_text()
        if not result.rstrip().endswith("D2 COMPLETE") or "FAIL " in result:
            raise RuntimeError(f"Verification failed. See {path}")
    print(f"D2 {args.mode} verified in {args.output}")


if __name__ == "__main__":
    main()
