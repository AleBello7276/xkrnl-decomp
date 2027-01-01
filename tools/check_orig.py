"""Verify original build inputs listed in a project-relative SHA-1 manifest."""

import argparse
import hashlib
import re
import sys
from pathlib import Path


def read_manifest(manifest: Path) -> dict[Path, str]:
    files = {}
    for number, line in enumerate(manifest.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip():
            continue
        match = re.fullmatch(r"([0-9a-fA-F]{40})  (.+)", line)
        if not match:
            raise ValueError(f"{manifest}:{number}: expected SHA-1 and file path")
        path = Path(match[2])
        if path in files:
            raise ValueError(f"{manifest}:{number}: duplicate path {path}")
        files[path] = match[1].lower()
    if not files:
        raise ValueError(f"{manifest}: no original files listed")
    return files


def check_orig(manifest: Path) -> list[Path]:
    try:
        files = read_manifest(manifest)
    except (OSError, ValueError) as error:
        sys.exit(str(error))

    errors = []
    for path, expected in files.items():
        try:
            digest = hashlib.sha1(usedforsecurity=False)
            with path.open("rb") as f:
                for chunk in iter(lambda: f.read(1024 * 1024), b""):
                    digest.update(chunk)
        except FileNotFoundError:
            errors.append(f"{path}: missing")
        except OSError as error:
            errors.append(f"{path}: {error.strerror}")
        else:
            actual = digest.hexdigest()
            if actual != expected:
                errors.append(f"{path}: SHA-1 mismatch (expected {expected}, got {actual})")
    if errors:
        errors.append(f"Use the original files listed in {manifest} at the paths above.")
        sys.exit("\n".join(errors))
    return list(files)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--stamp", type=Path, help="Ninja output to touch on success")
    args = parser.parse_args()
    files = check_orig(args.manifest)
    if args.stamp:
        # Record dependencies only after verification so a fresh checkout with
        # missing files gets the full diagnostics from this script.
        def escape(path: Path) -> str:
            return path.as_posix().replace(" ", "\\ ")

        Path(f"{args.stamp}.d").write_text(
            f"{escape(args.stamp)}: {' '.join(map(escape, files))}\n", encoding="utf-8"
        )
        args.stamp.touch()
