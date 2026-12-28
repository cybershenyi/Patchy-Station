"""Build the local OCR field index from the sibling editor's training profiles."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import os
import tempfile


def replace(path, data):
    if path.exists() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as file:
        file.write(data)
    os.replace(file.name, path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--library", type=Path)
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()
    stamp = args.output.with_suffix(".checked.json")
    today = (datetime.datetime.now(datetime.timezone.utc) + datetime.timedelta(hours=8)).date().isoformat()
    local = Path(__file__).with_name("bigbang-bill-fields.json").read_bytes()
    local_hash = hashlib.sha256(local).hexdigest()
    library = args.source / "training-samples.js"
    raw = library.read_bytes() if library.is_file() else b"{}"
    extra = args.library.read_bytes() if args.library else None
    library_hash = hashlib.sha256(raw + b"\0" + extra if extra else raw).hexdigest()
    previous = json.loads(stamp.read_text()) if stamp.exists() else {}
    if not args.force and args.output.exists() and previous.get("schema") == 3 and previous.get("date") == today and previous.get("local") == local_hash and previous.get("library") == library_hash:
        return
    raw = raw.decode("utf-8")
    profiles, _ = json.JSONDecoder().raw_decode(raw[raw.index("{"):])
    if extra is not None:
        data = json.loads(extra)
        if data.get("format") != "glyphdesk-training-v1" or not isinstance(data.get("profiles"), dict):
            raise ValueError("Unsupported training library")
        profiles.update(data["profiles"])
    # Coordinates, type hints and sampled colours are all the native renderer needs.
    index = {}
    def packed_field(field):
        out = {k: field[k] for k in ("key", "x", "y", "w", "h", "font", "color", "bg") if k in field}
        alignment = field.get("defaultAlign") or field.get("textAlign")
        if alignment in ("left", "center", "right"):
            out["defaultAlign"] = alignment
        return out

    for fingerprint, profile in profiles.items():
        if len(fingerprint) != 64 or not all(c in "0123456789abcdef" for c in fingerprint):
            raise ValueError("Unexpected sample fingerprint")
        fields = [packed_field(field)
                  for field in profile["fields"] if all(k in field for k in ("x","y","w","h"))]
        for field in fields:
            field["device"] = profile.get("device", "")
            field["layout"] = profile.get("layout", "")
            field["system"] = profile.get("system", "")
            field["app"] = profile.get("app", "")
        index[fingerprint] = fields
    for fingerprint, fields in json.loads(local).items():
        existing = index.get(fingerprint, [])
        keys = {field["key"] for field in fields}
        index[fingerprint] = fields + [field for field in existing if field["key"] not in keys]
    encoded = json.dumps(index, ensure_ascii=False, separators=(",", ":")).encode()
    replace(args.output, encoded)
    replace(stamp, json.dumps({"schema": 3, "date": today, "local": local_hash, "library": library_hash, "profiles":len(index),
                                "sha256":hashlib.sha256(encoded).hexdigest()}).encode())
    print("Big Bang OCR training profiles:", len(index))


if __name__ == "__main__":
    main()
