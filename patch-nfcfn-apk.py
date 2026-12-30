#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Add Android 11's process observer callback to the stock SH-02J NFC app."""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import zipfile

TOOLS = Path(__file__).resolve().parents[3] / "prebuilts/extract-tools/common/smali"
CLASS = "com/android/nfc/ForegroundUtils.smali"
CALLBACK = ".method public onForegroundServicesChanged(III)V"
METHOD = CALLBACK + """
    .registers 4

    return-void
.end method
"""


def disassemble(dex, directory):
    subprocess.run(["java", "-jar", TOOLS / "baksmali.jar", "d", dex, "-o", directory],
                   check=True)
    return directory / CLASS


def patch(dex, tmp):
    source = disassemble(dex, tmp / "src")
    text = source.read_text()
    if CALLBACK in text:
        return
    anchor = ".method public onProcessDied(II)V"
    if text.count(anchor) != 1:
        raise SystemExit("Unexpected ForegroundUtils implementation")
    source.write_text(text.replace(anchor, METHOD + "\n" + anchor))
    subprocess.run(["java", "-jar", TOOLS / "smali.jar", "a", "-j", "1", tmp / "src", "-o", dex],
                   check=True)
    if disassemble(dex, tmp / "check").read_text().count(METHOD) != 1:
        raise SystemExit("NFC callback failed DEX round trip")


def rebuild(src, dst, dex):
    with zipfile.ZipFile(dst, "w") as out:
        for entry in src.infolist():
            name = entry.filename
            if name.startswith("META-INF/CERT.") or name == "META-INF/MANIFEST.MF":
                continue
            payload = dex if name == "classes.dex" else src.read(entry)
            entry.extra = b""
            if entry.compress_type == zipfile.ZIP_STORED:
                # A complete extra field keeps both the ZIP parser and zipalign happy.
                pad = -(out.fp.tell() + 30 + len(name.encode())) % 4
                if pad:
                    entry.extra = struct.pack("<HH", 0xffff, pad) + bytes(pad)
            out.writestr(entry, payload)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=args.apk.parent) as work:
        tmp = Path(work)
        with zipfile.ZipFile(args.apk) as src:
            dex = tmp / "classes.dex"
            dex.write_bytes(src.read("classes.dex"))
            patch(dex, tmp)
            rebuild(src, tmp / "patched.apk", dex.read_bytes())
        os.replace(tmp / "patched.apk", args.apk)


if __name__ == "__main__":
    main()
