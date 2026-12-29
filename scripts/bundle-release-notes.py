"""Build the offline update_info.json from the release entries present at packaging time."""

import datetime
import json
import re
import sys
from pathlib import Path


def releases(path):
    lines = path.read_text(encoding="utf-8").splitlines()
    for index, line in enumerate(lines):
        heading = re.fullmatch(r"#{2,3} (\d+(?:\.\d+)*) - (.+)", line)
        beta = re.fullmatch(r"## (\d+(?:\.\d+)*)(?: Beta \d+)? · .+", line)
        if beta:
            date = lines[index + 1].removeprefix("<!-- ").removesuffix(" -->")
            heading = re.fullmatch(r"## (\S+) - (.+)", f"## {beta[1]} - {date}")
            index += 1
        if not heading:
            continue
        version, date = heading.groups()
        body = [line] if beta else []
        for following in lines[index + 1:]:
            if re.match(r"^#{1,3} |^\[Older releases\]", following):
                break
            body.append(following)
        markdown = "\n".join(body).strip()
        if not markdown:
            raise ValueError(f"{path}: empty notes for {version}")
        yield {"version": version, "date": datetime.datetime.strptime(date, "%B %d, %Y").date().isoformat(),
               "notes": {"en": markdown}}


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    running, output = sys.argv[1:]
    entries = [entry for name in ("README.md", "RELEASE-HISTORY.md") for entry in releases(root / name)]
    for entry in entries:
        translation = root / "docs" / "releases" / f"studio-v{entry['version']}-zh-CN.md"
        if translation.is_file():
            chinese = translation.read_text(encoding="utf-8").strip()
            if chinese:
                entry["notes"]["zh"] = chinese
    versions = [entry["version"] for entry in entries]
    if running not in versions or len(set(versions)) != len(versions):
        raise ValueError(f"Release history must include {running} and have one entry per version")
    current = next(item for item in entries if item["version"] == running)
    if not re.search(r"[一-鿿]", current["notes"].get("zh", "")):
        raise ValueError(f"Missing Chinese release notes in docs/releases/studio-v{running}-zh-CN.md")
    data = json.dumps({"format": 1, "releases": entries}, ensure_ascii=False).encode("utf-8")
    target = Path(output)
    if not target.exists() or target.read_bytes() != data:
        target.write_bytes(data)
