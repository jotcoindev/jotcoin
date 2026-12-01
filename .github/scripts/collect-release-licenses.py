#!/usr/bin/env python3
"""Retain notices from the Jotcoin source and the selected depends downloads."""

from pathlib import Path
import shutil
import sys
import tarfile


def notice(name):
    return name.upper().startswith(("COPYING", "COPYRIGHT", "LICENSE", "LICENCE", "NOTICE"))


def main():
    root, stage = map(Path, sys.argv[1:])
    licenses = stage / "licenses"
    for path in (root / "src").rglob("*"):
        if path.is_file() and notice(path.name):
            target = licenses / "jotcoin" / path.relative_to(root)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)

    for path in sorted((root / "depends" / "sources").iterdir()):
        if not path.is_file() or not tarfile.is_tarfile(path):
            continue
        with tarfile.open(path) as source:
            for member in source:
                relative = Path(member.name)
                if (not member.isfile() or relative.is_absolute() or ".." in relative.parts
                        or len(relative.parts) > 2 or not notice(relative.name)):
                    continue
                target = licenses / "depends" / path.name / relative.name
                target.parent.mkdir(parents=True, exist_ok=True)
                with source.extractfile(member) as contents, target.open("wb") as output:
                    shutil.copyfileobj(contents, output)


if __name__ == "__main__":
    main()
