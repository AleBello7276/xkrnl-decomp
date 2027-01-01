#!/usr/bin/env python3
"""
gen_objects.py - Generate objects.json from jeff's build/config.json

Reads the split unit list produced by `jeff xex split` and adds new units
to objects.json with status "MISSING". Existing library settings and
object configurations are preserved.

Usage:
    python3 gen_objects.py [-v VERSION] [--build BUILD_DIR] [--out OBJECTS_JSON]
                           [--mw-version VERSION] [--cflags-key KEY]
                           [--progress-category CAT]
"""

import argparse
import json
import re
import sys
from pathlib import Path

from tools.defines_common import DEFAULT_VERSION, VERSIONS


def is_gap_fill(name: str) -> bool:
    """Return True for auto-generated gap-fill units (not from PDB)."""
    return re.match(r"^auto_\d{2}_[0-9A-Fa-f]{8}_", name) is not None


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "-v", "--version",
        choices=VERSIONS,
        type=str.upper,
        default=VERSIONS[DEFAULT_VERSION],
        help=f"version to build (default: {VERSIONS[DEFAULT_VERSION]})",
    )
    parser.add_argument("--build", default=None, help="Build directory (default: build/<version>)")
    parser.add_argument("--out", default=None, help="Output path (default: config/<version>/objects.json)")
    parser.add_argument("--mw-version", default="X360/16.00.11886.00", help="Compiler version string")
    parser.add_argument("--cflags-key", default="base", help="cflags key from config.json (default: base)")
    parser.add_argument("--progress-category", default="main", help="Progress category (default: main)")
    parser.add_argument("--include-gaps", action="store_true", help="Also include auto_* gap-fill units")
    args = parser.parse_args()

    if args.build is None:
        args.build = f"build/{args.version}"
    if args.out is None:
        args.out = f"config/{args.version}/objects.json"

    build_config = Path(args.build) / "config.json"
    if not build_config.exists():
        sys.exit(f"ERROR: {build_config} not found. Run `jeff xex split` first.")

    try:
        with open(build_config, encoding="utf-8") as f:
            data = json.load(f)
    except json.JSONDecodeError as exc:
        sys.exit(f"ERROR: Invalid JSON in {build_config}: {exc}")

    units = data.get("units") if isinstance(data, dict) else None
    if not isinstance(units, list) or not units:
        sys.exit(f"ERROR: Expected a non-empty units list in {build_config}")

    out_path = Path(args.out)
    libraries: dict = {}
    if out_path.exists():
        with open(out_path, encoding="utf-8") as f:
            libraries = json.load(f)

    # The build looks up units by exact split name, even in custom libraries.
    # Object.resolve adds the source directory when it constructs the file path.
    existing = {name for lib in libraries.values() for name in lib["objects"]}
    seen: set[str] = set()
    skipped_gaps = 0
    added = 0
    for index, unit in enumerate(units):
        name = unit.get("name") if isinstance(unit, dict) else None
        if not isinstance(name, str) or not name.strip():
            sys.exit(f"ERROR: Invalid unit name at units[{index}] in {build_config}")
        if name in seen:
            sys.exit(f"ERROR: Duplicate unit {name} in {build_config}")
        seen.add(name)

        if not args.include_gaps and is_gap_fill(name):
            skipped_gaps += 1
            continue
        if name in existing:
            continue

        lib = name.split("/", 1)[0] if "/" in name else "_misc"
        if lib not in libraries:
            libraries[lib] = {
                "progress_category": args.progress_category,
                "mw_version": args.mw_version,
                "cflags": args.cflags_key,
                "objects": {},
            }
        libraries[lib]["objects"][name] = "MISSING"
        added += 1

    if skipped_gaps == len(units):
        sys.exit(f"ERROR: No named units in {build_config} after filtering gaps")

    if added:
        out_path.parent.mkdir(parents=True, exist_ok=True)
        with open(out_path, "w", encoding="utf-8") as f:
            json.dump(dict(sorted(libraries.items())), f, indent=4)
            f.write("\n")

    print(f"{out_path}: {len(existing) + added} units in {len(libraries)} libraries ({added} new)")
    if skipped_gaps:
        print(f"  (skipped {skipped_gaps} auto-generated gap-fill units; use --include-gaps to include)")


if __name__ == "__main__":
    main()
