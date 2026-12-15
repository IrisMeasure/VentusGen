#!/usr/bin/env python3
"""Assemble the VentusGen release zips from a source tree and five executables.

The script is deliberately standalone (standard library only) so it can be run
locally against downloaded CI artefacts and inside the release workflow with the
same result.  Zip entries are written in sorted order with a fixed timestamp and
fixed permissions, so the same inputs produce the same zip bytes on the same
Python/zlib build.

Payload (15 files per zip):
  VentusGen.exe
  LICENSE, NOTICE, THIRD_PARTY_NOTICES.md
  LICENSES/*            (10 files)
  docs/input_reference.md

Not packaged on purpose: README.md, CHANGELOG.md, DEPENDENCIES.md, examples/,
docs/known_divergences/, docs/benchmarks.md, docs/figures/, tools/, src/, tests/.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path
from typing import NoReturn

ROOT_FILES = [
    "LICENSE",
    "NOTICE",
    "THIRD_PARTY_NOTICES.md",
]

# directory -> exact number of files that must be present
DIR_EXPECT = {
    "LICENSES": 10,
}

EXTRA_FILES = [
    "docs/input_reference.md",
]

PAYLOAD_COUNT = len(ROOT_FILES) + sum(DIR_EXPECT.values()) + len(EXTRA_FILES)  # 14
ZIP_FILE_COUNT = PAYLOAD_COUNT + 1  # + VentusGen.exe = 15

# variant -> zip name; the variant order is also the order used in the manifest
VARIANTS = {
    "msvc": "VentusGen-{version}-win64-msvc-avx2.zip",
    "clang-cl": "VentusGen-{version}-win64-clang-cl-avx2.zip",
    "clang-cl-avx512": "VentusGen-{version}-win64-clang-cl-avx512.zip",
    "cuda12": "VentusGen-{version}-win64-msvc-cuda12.9-avx2.zip",
    "cuda134": "VentusGen-{version}-win64-msvc-cuda13.4-avx2.zip",
}


def fail(message: str) -> NoReturn:
    print(f"error: {message}", file=sys.stderr)
    raise SystemExit(2)


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def collect_payload(source: Path) -> list[tuple[str, bytes]]:
    entries: list[tuple[str, bytes]] = []

    for name in ROOT_FILES:
        path = source / name
        if not path.is_file():
            fail(f"missing payload file: {path}")
        entries.append((name, path.read_bytes()))

    for dirname, expected in DIR_EXPECT.items():
        directory = source / dirname
        if not directory.is_dir():
            fail(f"missing payload directory: {directory}")
        files = sorted(p for p in directory.rglob("*") if p.is_file())
        if len(files) != expected:
            fail(f"{dirname}/ has {len(files)} files, expected {expected}")
        for path in files:
            arcname = path.relative_to(source).as_posix()
            entries.append((arcname, path.read_bytes()))

    for name in EXTRA_FILES:
        path = source / name
        if not path.is_file():
            fail(f"missing payload file: {path}")
        entries.append((name, path.read_bytes()))

    if len(entries) != PAYLOAD_COUNT:
        fail(f"payload has {len(entries)} files, expected {PAYLOAD_COUNT}")
    return entries


def write_zip(out: Path, entries: list[tuple[str, bytes]], exe: bytes) -> None:
    """Write a deterministic zip: sorted names, fixed timestamp and mode."""
    items = sorted(entries, key=lambda item: item[0]) + [("VentusGen.exe", exe)]
    with zipfile.ZipFile(out, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for arcname, data in items:
            info = zipfile.ZipInfo(arcname, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.create_system = 3  # Unix, keeps the zip platform independent
            info.external_attr = 0o100644 << 16
            zf.writestr(info, data)


def extract_notes(source: Path, version: str) -> str:
    changelog = (source / "CHANGELOG.md").read_text(encoding="utf-8")
    lines = changelog.splitlines()
    start = None
    for index, line in enumerate(lines):
        if re.match(rf"^## \[{re.escape(version)}\]", line):
            start = index
            break
    if start is None:
        fail(f"CHANGELOG.md has no '## [{version}]' section")
    end = len(lines)
    for index in range(start + 1, len(lines)):
        if lines[index].startswith("## ["):
            end = index
            break
    body = "\n".join(lines[start:end]).strip() + "\n"
    return body


def main() -> None:
    parser = argparse.ArgumentParser(description="Build the VentusGen release zips")
    parser.add_argument("--version", required=True, help="release version, e.g. 0.1.0")
    parser.add_argument("--commit", default="", help="source commit recorded in the manifest")
    parser.add_argument("--source", default=".", help="source tree root")
    parser.add_argument("--out", required=True, help="output directory")
    parser.add_argument("--exe", action="append", default=[], metavar="VARIANT=PATH")
    parser.add_argument(
        "--allow-missing-variants",
        action="store_true",
        help="package only the variants given with --exe (default: require all of them)",
    )
    parser.add_argument("--notes-out", default="", help="write the CHANGELOG section for the release body")
    args = parser.parse_args()

    version = args.version.lstrip("v")
    if not re.fullmatch(r"\d+\.\d+\.\d+([-.][0-9A-Za-z.-]+)?", version):
        fail(f"unexpected version string: {args.version}")

    source = Path(args.source).resolve()
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)

    exe_paths: dict[str, Path] = {}
    for item in args.exe:
        if "=" not in item:
            fail(f"--exe expects VARIANT=PATH, got {item!r}")
        variant, raw = item.split("=", 1)
        if variant not in VARIANTS:
            fail(f"unknown variant {variant!r}; expected one of {', '.join(VARIANTS)}")
        if variant in exe_paths:
            fail(f"duplicate variant: {variant}")
        path = Path(raw).resolve()
        if not path.is_file():
            fail(f"executable not found: {path}")
        if path.stat().st_size < 1_000_000:
            fail(f"executable looks too small ({path.stat().st_size} bytes): {path}")
        exe_paths[variant] = path

    missing = [variant for variant in VARIANTS if variant not in exe_paths]
    if missing and not args.allow_missing_variants:
        fail(f"missing executables for: {', '.join(missing)}")
    if not exe_paths:
        fail("no executables were given")

    payload = collect_payload(source)

    manifest: dict[str, object] = {
        "version": version,
        "commit": args.commit,
        "payload_files": PAYLOAD_COUNT,
        "zips": [],
    }

    for variant, name_template in VARIANTS.items():
        if variant not in exe_paths:
            continue
        exe = exe_paths[variant].read_bytes()
        zip_name = name_template.format(version=version)
        zip_path = out / zip_name
        write_zip(zip_path, payload, exe)

        with zipfile.ZipFile(zip_path) as zf:
            names = zf.namelist()
            if len(names) != ZIP_FILE_COUNT:
                fail(f"{zip_name} has {len(names)} entries, expected {ZIP_FILE_COUNT}")
            if "VentusGen.exe" not in names:
                fail(f"{zip_name} is missing VentusGen.exe")
            for forbidden in ("docs/benchmarks.md", "docs/figures/"):
                if any(name.startswith(forbidden) for name in names):
                    fail(f"{zip_name} contains forbidden path {forbidden}")

        zip_sha = sha256_file(zip_path)
        sidecar = out / f"{zip_name}.sha256"
        sidecar.write_text(f"{zip_sha}  {zip_name}\n", encoding="utf-8", newline="\n")

        record = {
            "variant": variant,
            "zip": zip_name,
            "zip_bytes": zip_path.stat().st_size,
            "zip_sha256": zip_sha,
            "files": len(names),
            "exe_bytes": len(exe),
            "exe_sha256": sha256_bytes(exe),
        }
        manifest["zips"].append(record)
        print(
            f"{zip_name:50s} {record['zip_bytes']:>10,} B  {zip_sha[:16]}...  "
            f"exe {record['exe_sha256'][:16]}...  {record['files']} files"
        )

    manifest_path = out / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(f"manifest: {manifest_path}")

    if args.notes_out:
        notes_path = Path(args.notes_out)
        notes_path.write_text(extract_notes(source, version), encoding="utf-8", newline="\n")
        print(f"release body: {notes_path}")


if __name__ == "__main__":
    main()
