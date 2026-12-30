#!/usr/bin/env python3
"""Retarget the Oreo Sony NFC blob to Android 11's merged HIDL runtime."""

from __future__ import annotations

import pathlib
import sys


REPLACEMENTS = (
    (b"libhidltransport.so\0", b"libhidlbase.so\0" + b"\0" * 5),
    (b"libhwbinder.so\0", b"libhidlbase.so\0"),
)


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <libnfc-sony.so>", file=sys.stderr)
        return 2

    path = pathlib.Path(sys.argv[1])
    data = path.read_bytes()
    changed = False

    for old, new in REPLACEMENTS:
        count = data.count(old)
        if count > 1:
            raise SystemExit(f"unexpected {old[:-1].decode()} occurrence count: {count}")
        if count == 1:
            data = data.replace(old, new, 1)
            changed = True

    if changed:
        path.write_bytes(data)

    for old, _ in REPLACEMENTS:
        if old in data:
            raise SystemExit(f"failed to remove legacy dependency {old[:-1].decode()}")

    print(f"patched legacy HIDL dependencies in {path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
