#!/usr/bin/env python3
"""Inject the AegisDX package into vodka-win64.zip and refresh SHA256SUMS.txt.

Used by .github/workflows/release.yml. Layout kept in sync with the launcher's
Install AegisDX button, which reads <launcher>/aegisdx/dxgi.dll.
"""
import hashlib
import sys
import zipfile
from pathlib import Path


def main() -> None:
    dist = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("artifacts/vodka-dist")
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("out")
    dll, ini, readme = out / "dxgi.dll", out / "aegisdx.ini", out / "README.md"
    for file in (dll, ini, readme):
        if not file.is_file():
            sys.exit(f"missing {file}")

    zip_path = dist / "vodka-win64.zip"
    if zip_path.is_file():
        tmp = zip_path.with_suffix(".zip.tmp")
        with zipfile.ZipFile(zip_path) as src, zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as dst:
            names = set()
            for item in src.infolist():
                if item.filename.startswith("aegisdx/"):
                    continue  # replace stale copies from a previous run
                dst.writestr(item, src.read(item.filename))
                names.add(item.filename)
            for arc, path in (("aegisdx/dxgi.dll", dll), ("aegisdx/aegisdx.ini", ini), ("aegisdx/README.md", readme)):
                if arc not in names:
                    dst.write(path, arc)
        tmp.replace(zip_path)
        print(f"merged AegisDX into {zip_path}")

    if dist.is_dir():
        lines = []
        for file in sorted(dist.iterdir()):
            if file.is_file() and file.name != "SHA256SUMS.txt":
                digest = hashlib.sha256(file.read_bytes()).hexdigest()
                lines.append(f"{digest}  {file.name}\n")
        (dist / "SHA256SUMS.txt").write_text("".join(lines), "ascii")
        print(f"wrote {dist / 'SHA256SUMS.txt'} ({len(lines)} entries)")


if __name__ == "__main__":
    main()
