"""Verify Qt's build outputs and stage or check the translations read by Patchy."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def check(source, destination, sync):
    data = source.read_bytes()
    if not data.startswith(bytes.fromhex("3cb86418caef9c95cd211cbf60a1bddd")):
        raise SystemExit(f"Invalid Qt translation: {source}")
    if destination.is_file() and destination.read_bytes() == data:
        return
    if sync:
        destination.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
            fresh = Path(tmp) / destination.name
            shutil.copyfile(source, fresh)
            os.replace(fresh, destination)
    if not destination.is_file() or destination.read_bytes() != data:
        raise SystemExit(f"Missing or stale translation: {destination}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--lrelease")
    mode.add_argument("--stage", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    build = args.build
    codes = (build / "languages.txt").read_text(encoding="utf-8").splitlines()
    sources = Path(__file__).resolve().parents[1] / "translations"
    expected = {p.stem[7:] for p in sources.glob("patchy_*.ts") if p.name != "patchy_en.ts"}
    if not codes or len(codes) != len(expected) or set(codes) != expected:
        raise SystemExit("The build language list and source catalogs disagree")
    if args.lrelease:
        # A copied build directory may have stale files with newer timestamps.
        with tempfile.TemporaryDirectory(dir=build) as tmp:
            for code in codes:
                name = f"patchy_{code}"
                fresh = Path(tmp) / (name + ".qm")
                subprocess.run([args.lrelease, "-silent", str(sources / (name + ".ts")),
                                "-qm", str(fresh)], check=True)
                check(fresh, build / fresh.name, False)
    else:
        dest = args.stage or args.verify
        for code in codes:
            for prefix in ("patchy", "qtbase", "gmic"):
                path = build / f"{prefix}_{code}.qm"
                if prefix == "patchy" or path.exists():
                    check(path, dest / path.name, bool(args.stage))
    print(f"Verified {len(codes)} Patchy languages in {args.stage or args.verify or build}")


if __name__ == "__main__":
    main()
