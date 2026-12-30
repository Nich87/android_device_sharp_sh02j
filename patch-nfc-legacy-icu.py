#!/usr/bin/env python3
"""Retarget the Oreo Sony NFC JNI blob from ICU 58 to Android 11 ICU 66."""

from __future__ import annotations

import pathlib
import sys


SYMBOLS = (
    "UCNV_FROM_U_CALLBACK_STOP",
    "UCNV_TO_U_CALLBACK_STOP",
    "ucnv_close",
    "ucnv_convertEx",
    "ucnv_open",
    "ucnv_setFromUCallBack",
    "ucnv_setToUCallBack",
)


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <libnfc_sony_jni.so>", file=sys.stderr)
        return 2

    path = pathlib.Path(sys.argv[1])
    data = path.read_bytes()
    changed = False

    for symbol in SYMBOLS:
        old = f"{symbol}_58".encode() + b"\0"
        new = f"{symbol}_66".encode() + b"\0"
        old_count = data.count(old)
        new_count = data.count(new)
        if old_count == 1 and new_count == 0:
            data = data.replace(old, new, 1)
            changed = True
        elif old_count == 0 and new_count == 1:
            continue
        else:
            raise SystemExit(
                f"unexpected symbol counts for {symbol}: "
                f"ICU58={old_count} ICU66={new_count}"
            )

    if changed:
        path.write_bytes(data)

    for symbol in SYMBOLS:
        old = f"{symbol}_58".encode() + b"\0"
        new = f"{symbol}_66".encode() + b"\0"
        if old in data or data.count(new) != 1:
            raise SystemExit(f"failed to retarget ICU symbol {symbol}")

    print(f"patched legacy ICU symbols in {path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
