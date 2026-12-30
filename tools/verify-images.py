#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check SH-02J images offline, using the build's host tools and debugfs."""
import argparse
import gzip
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import zipfile
import sys
import json

DEVICE = Path(__file__).resolve().parents[1]
ROOT = DEVICE.parents[2]
HOST = ROOT / "out/host/linux-x86/bin"
PRODUCT = ROOT / "out/target/product/sh02j"
BLOBS = ROOT / "vendor/sharp/sh02j/proprietary"
VENDOR_FILES = """
bin/vfmService bin/hw/android.hardware.nfc@1.0-service etc/libnfc-sony.conf
bin/hw/vendor.qti.esepowermanager@1.0-service
bin/hw/android.hardware.biometrics.fingerprint@2.1-service
bin/hw/android.hardware.bluetooth@1.0-service-qti
bin/hw/android.hardware.health@2.1-service
bin/hw/android.hardware.drm@1.3-service.sh02j
bin/hw/android.hardware.media.omx@1.0-service
bin/hw/android.hardware.wifi@1.0-service
bin/hw/android.hardware.power-service.sh02j
bin/hw/android.hardware.vibrator-service.sh02j
bin/hw/android.hardware.lights-service.sh02j
bin/hw/android.hardware.thermal@2.0-service.qti
bin/hw/android.hardware.configstore@1.1-service
bin/hw/android.hardware.memtrack@1.0-service
bin/hw/android.hardware.audio.service
bin/pm-service bin/pm-proxy lib/libperipheral_client.so
lib/hw/audio.primary.msm8937.so lib/libacdbloader.so
etc/mixer_paths_mtp.xml etc/audio_platform_info.xml etc/audio_policy_configuration.xml
lib/hw/android.hardware.audio@6.0-impl.so
lib/hw/android.hardware.audio.effect@6.0-impl.so
lib/hw/android.hardware.soundtrigger@2.2-impl.so
lib/hw/android.hardware.memtrack@1.0-impl.so
lib/hw/memtrack.msm8937.so etc/powerhint.json
bin/hw/wpa_supplicant bin/wcnss_service bin/hw/rild
etc/init/hw/init.qcom.rc etc/init/hw/init.target.rc
etc/init/init.sh02j.rc etc/init/init.sh02j.power.rc
etc/init/android.hardware.biometrics.fingerprint@2.1-service.rc
etc/permissions/android.hardware.fingerprint.xml
etc/vintf/manifest.xml etc/vintf/compatibility_matrix.xml
etc/selinux/precompiled_sepolicy etc/selinux/vendor_sepolicy.cil
etc/selinux/vendor_file_contexts etc/fstab.qcom ueventd.rc
lib/hw/fingerprint.default.so lib/libvfmClient.so lib/libvalAuth.so
lib/libQSEEComAPI.so lib/libvfmtztransport.so lib/libmediadrm.so
lib/libandroid.so lib/libmmcamera2_sh_common.so
etc/audio_policy_volumes.xml etc/wifi/wpa_supplicant.conf etc/wifi/p2p_supplicant.conf
lib/oreo-compat/location/android.hardware.gnss@1.0.so
lib/oreo-compat/location/android.frameworks.sensorservice@1.0.so
lib/hw/hwcomposer.msm8937.so lib/libsdmcore.so lib/libsdmutils.so
lib/libdrmutils.so lib/libqdutils.so lib/libqservice.so lib/libgpu_tonemapper.so
lib/hw/gralloc.msm8937.so lib/libgrallocutils.so lib/libqdMetaData.so
lib/libhwc2on1adapter.so lib/libkeystore-engine-wifi-hidl.so lib/libkeystore-wifi-hidl.so
lib/modules/pronto/pronto_wlan.ko
""".split()
SYSTEM_FILES = """
system/bin/sh02j-felica-init system/lib/libvalAuth.so system/lib/libQSEEComAPI.so
system/lib/libvfmtztransport.so system/etc/init/init.sh02j.rc
system/lib/modules/pronto/pronto_wlan.ko system/framework/framework-res.apk
system/bin/charger system/app/NfcFn/NfcFn.apk
""".split()


def require(test, message):
    if not test:
        raise SystemExit(message)


def checksum(file):
    with file.open("rb") as src:
        digest = hashlib.sha256()
        for chunk in iter(lambda: src.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def command(*cmd, **kwargs):
    return subprocess.run(cmd, text=True, check=True, stdout=subprocess.PIPE, **kwargs).stdout


def image(name, size, output, work):
    sparse = PRODUCT / (name + ".img")
    raw = output / (name + ".raw.img")
    with sparse.open("rb") as f:
        compressed = f.read(4) == bytes.fromhex("3aff26ed")
    if compressed:
        subprocess.run([HOST / "simg2img", sparse, raw], check=True)
    else:
        shutil.copyfile(sparse, raw)
    require(raw.stat().st_size == size, f"{raw}: incorrect image size")
    print(checksum(raw), raw, size, flush=True)
    print(command("e2fsck", "-fn", raw), end="")
    tree = work / name
    tree.mkdir()
    # rdump tries to restore ownership even when the caller is unprivileged.
    with (output / (name + ".dump.log")).open("w") as log:
        command("debugfs", "-R", f'rdump / "{tree}"', raw, stderr=log)
    errors = (output / (name + ".dump.log")).read_text().splitlines()[1:]
    require(all("while changing ownership" in msg for msg in errors), f"Inspect {name}.dump.log")
    return raw, tree


def metadata(raw, tree, files, output, every_label=False):
    paths = ["/" + f for f in files]
    if every_label:
        paths = ["/"] + sorted("/" + str(p.relative_to(tree)) for p in tree.rglob("*"))
    requests = "".join(f'ea_get "{p}" security.selinux\n' for p in paths)
    requests += "".join(f"stat /{f}\n" for f in files)
    result = command("debugfs", "-f", "-", raw, input=requests)
    (output / (tree.name + ".metadata.txt")).write_text(result)
    labels = re.findall(r'security.selinux \(\d+\) = "([^"\\]+)', result.partition("debugfs: stat ")[0])
    require(len(labels) == len(paths) and all(":unlabeled:" not in x for x in labels),
            f"{tree.name}: invalid SELinux labels, inspect metadata")
    contexts = dict(zip(paths, labels, strict=True))
    expected_labels = {
        "/bin/pm-service": "per_mgr_exec",
        "/bin/pm-proxy": "per_mgr_exec",
        "/bin/vfmService": "vfmService_exec",
        "/etc/libnfc-sony.conf": "vendor_configs_file",
        "/bin/thermal-engine": "thermal-engine_exec",
        "/bin/msm_irqbalance": "msm_irqbalance_exec",
        "/bin/wcnss_service": "wcnss_service_exec",
        "/lib/libperipheral_client.so": "vendor_file",
        "/lib/hw/audio.primary.msm8937.so": "vendor_file",
    } if tree.name == "vendor" else {
        "/system/bin/charger": "charger_exec",
        "/system/etc/libnfc-sony.conf": "system_file",
        "/system/bin/sh02j-felica-init": "sh02j_felica_init_exec",
    }
    for path, expected in expected_labels.items():
        require(contexts.get(path) == f"u:object_r:{expected}:s0",
                f"Unexpected label for {path}: {contexts.get(path)}")
    for f, section in zip(files, result.split("debugfs: stat ")[1:], strict=True):
        mode = re.search(r"Type: regular\s+Mode:\s+(\d+)", section)
        require(mode and (int(mode[1], 8) & 0o444) == 0o444, f"Unreadable {f}")
        require("User:     0" in section, f"Unexpected owner for {f}")
        if "/bin/" in "/" + f:
            require(int(mode[1], 8) & 0o111 == 0o111, f"Non-executable {f}")
        require((tree / f).stat().st_size > 0, f"Empty file {f}")
    print(f"{tree.name}: verified {len(paths)} SELinux labels and {len(files)} critical file modes")


def verify_vendor(tree, reference=None):
    require(not (tree / "lib/mediacodec-a11").exists(), "Obsolete media runtime")
    for config in ("wpa_supplicant.conf", "p2p_supplicant.conf"):
        require(checksum(tree / "etc/wifi" / config) == checksum(DEVICE / "configs/wifi" / config),
                f"Unexpected Wi-Fi configuration: {config}")
    installed = {str(p.relative_to(tree)) for p in tree.rglob("*") if p.is_symlink() or p.is_file()}
    omitted = set((DEVICE / "vendor-omissions.txt").read_text().splitlines())
    unexpected = installed & (omitted | {"bin/hw/android.hardware.nfc@1", "bin/hw/vendor.qti.esepowermanager@1"})
    require(not unexpected, f"Unexpected vendor files: {unexpected}")
    for path in ("etc/init/vendor_flash_recovery.rc", "bin/install-recovery.sh", "recovery-from-boot.p"):
        require(path not in installed, f"Unexpected recovery updater: {path}")
    if reference:
        original = {str(p.relative_to(reference)) for p in reference.rglob("*")
                    if p.is_symlink() or p.is_file()}
        for f in sorted(original - installed):
            print(f"vendor removed: {f}")
        for f in sorted(installed - original):
            print(f"vendor added: {f}")
    for line in (DEVICE / "vendor-symlinks.txt").read_text().splitlines()[1:]:
        rel, target = line.split("|")
        require(str((tree / rel).readlink()) == target, f"Wrong symlink {rel}")
    verified = 0
    for row in (DEVICE / "proprietary-files.txt").read_text().splitlines()[1:]:
        origin, path, digest = row.split("|")
        require(origin.startswith(("system/", "vendor/")), f"Non-stock input: {origin}")
        if path == "vendor/etc/audio_policy_volumes.xml":
            digest = "f2b95e0341e4eca993285a4631ae3bcd4ae47c5bd96b2348ccd8a5183b941a15"
        if path.startswith("vendor/"):
            if path in ("vendor/etc/data/dsi_config.xml", "vendor/etc/data/netmgr_config.xml",
                        "vendor/etc/lm/ReferenceFeature.xml", "vendor/bin/init.class_main.sh",
                        "vendor/bin/init.qcom.sh", "vendor/bin/init.qcom.usb.sh"):
                digest = checksum(BLOBS / path)
            require(checksum(tree / path[7:]) == digest, f"Modified vendor file {path}")
            verified += 1
    print(f"Vendor entries {len(installed)}, exact SHA-256 matches for {verified} pinned files")
    props = (tree / "build.prop").read_text().splitlines()
    for prop in ("ro.product.first_api_level=23", "rild.libpath=/system/vendor/lib/libril-qc-qmi-1.so",
                 "audio.offload.disable=1", "vendor.audio_hal.period_size=192",
                 "dalvik.vm.heapgrowthlimit=96m", "dalvik.vm.heapsize=256m"):
        require(prop in props, f"Missing vendor property {prop}")
    for src in (DEVICE / "rootdir/etc/init").rglob("*.rc"):
        if src.name != "init.sh02j.system.rc":
            rel = src.relative_to(DEVICE / "rootdir")
            require(checksum(tree / rel) == checksum(src), f"Stale {rel}")
    for directory in ("light", "vibrator", "power"):
        for src in (DEVICE / directory).glob("*.rc"):
            require(checksum(src) == checksum(tree / "etc/init" / src.name), f"Stale {src}")
    power_rc = (tree / "etc/init/init.sh02j.power.rc").read_text()
    require("sampling_down_factor" not in power_rc and "mincpubw/governor" not in power_rc,
            "Obsolete power writes")
    hints = json.loads((tree / "etc/powerhint.json").read_text())
    nodes = {n["Name"]: n for n in hints["Nodes"]}
    for node in nodes.values():
        require(f'write {node["Path"]} {node["Values"][-1]}' in [line.strip() for line in power_rc.splitlines()],
                f"Missing idle config for {node}")
    for action in hints["Actions"]:
        require(0 < action["Duration"] <= 1500 and
                action["Value"] in nodes[action["Node"]]["Values"], f"Invalid hint {action}")
    for src in (tree / "etc/init").rglob("*.rc"):
        text = src.read_text()
        require(not re.search(r"^\s*setenv\s+LD_(?:LIBRARY_PATH|PRELOAD)\b", text, re.M),
                f"Secure exec strips linker environment variables in {src}")
        require(not re.search(r"^\s*(?:service|start)\s+ipacm(?:-diag)?\b", text, re.M),
                f"Unsupported IPA service in {src}")
        command(HOST / "host_init_verifier", "-p", tree / "etc/passwd", src)
    for name in ("precompiled_sepolicy", "vendor_sepolicy.cil", "vendor_file_contexts",
                 "vndservice_contexts", "vendor_hwservice_contexts"):
        rel = "etc/selinux/" + name
        require(checksum(tree / rel) == checksum(PRODUCT / "vendor" / rel), f"Stale {rel}")
    for name, service, label in (
            ("vndservice_contexts", "display.qservice", "sh02j_qdisplay_vndservice"),
            ("vendor_hwservice_contexts", "com.quicinc.cne.server::IServer", "sh02j_cne_hwservice")):
        entries = (tree / "etc/selinux" / name).read_text().splitlines()
        require([service, f"u:object_r:{label}:s0"] in [line.split() for line in entries],
                f"Missing {service} mapping in {name}")
    require(not checksum(tree / "lib/hw/hwcomposer.msm8937.so").startswith("ec8bbc609d0f"),
            "Old HWC prebuilt detected")


def verify_nfc(apk):
    command("apksigner", "verify", "--min-sdk-version", "21", apk)
    command("zipalign", "-c", "4", apk)
    with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(apk) as src:
        dex = Path(tmp) / "classes.dex"
        dex.write_bytes(src.read("classes.dex"))
        smali = Path(tmp) / "smali"
        command("java", "-jar", ROOT / "prebuilts/extract-tools/common/smali/baksmali.jar",
                "d", dex, "-o", smali)
        observer = (smali / "com/android/nfc/ForegroundUtils.smali").read_text()
        require(observer.count(".method public onForegroundServicesChanged(III)V") == 1,
                "Missing or duplicate Android 11 NFC observer callback")
    print("Verified NFC signature, ZIP alignment and process observer callback")


def verify_system(tree, vendor):
    verify_nfc(tree / "system/app/NfcFn/NfcFn.apk")
    for apk in tree.rglob("Sh02j*.apk"):
        raise SystemExit(f"Unexpected legacy bundled APK: {apk}")
    require("vendor.media.omx=0" in (tree / "system/etc/prop.default").read_text().splitlines(),
            "Unsafe OMX default")
    require("ro.adb.secure=1" in (tree / "system/etc/prop.default").read_text().splitlines(),
            "USB debugging requires host authentication on the working device")
    for row in (DEVICE / "proprietary-files.txt").read_text().splitlines()[1:]:
        _, f, digest = row.split("|")
        if f == "system/bin/vfmService":
            require(checksum(vendor / "bin/vfmService") == checksum(BLOBS / f),
                    "Unexpected Validity service on vendor")
            require(not (tree / f).exists(), "Stale system copy of vfmService")
        elif f == "system/etc/libnfc-sony.conf":
            require((tree / f).is_symlink() and (tree / f).readlink() == Path("/vendor/etc/libnfc-sony.conf"),
                    "Missing legacy Sony NFC configuration link")
            require(checksum(vendor / "etc/libnfc-sony.conf") == digest,
                    "Unexpected Sony NFC configuration")
        elif f.startswith("system/"):
            # The build signs system apps and repackages framework jars.
            source = PRODUCT if f.endswith((".apk", ".jar")) else BLOBS
            require(checksum(tree / f) == checksum(source / f), f"System mismatch: {f}")
    for f in ("system/lib/hw/fingerprint.default.so", "system/lib/libvfmClient.so",
              "system/bin/dhcp_broadcast_probe", "system/bin/sh02j-system-flash-retry",
              "system/bin/wcnss_service"):
        require(not (tree / f).exists(), f"Unexpected system file: {f}")
    require(checksum(tree / "system/lib/libvalAuth.so") == checksum(vendor / "lib/libvalAuth.so"),
            "Missing or stale vendor Validity library")
    require(checksum(tree / "system/lib/modules/pronto/pronto_wlan.ko") ==
            checksum(vendor / "lib/modules/pronto/pronto_wlan.ko"), "WLAN module mismatch")
    require(checksum(tree / "system/etc/init/init.sh02j.rc") ==
            checksum(DEVICE / "rootdir/etc/init/init.sh02j.system.rc"), "Stale system init")
    # ueventd has its own grammar. Its rules are compared with the ramdisk below.
    verifier = [HOST / "host_init_verifier", "-p", vendor / "etc/passwd"]
    for folder in ("system", "system/product", "system/system_ext"):
        verifier.extend(["-p", tree / folder / "etc/passwd"])
    scripts = [src for src in tree.rglob("*.rc") if not src.name.startswith("ueventd")]
    for src in scripts:
        command(*verifier, src)
    print(f"host_init_verifier passed for {len(scripts)} system and "
          f"{len(list((vendor / 'etc/init').rglob('*.rc')))} vendor scripts")
    subprocess.run([sys.executable, DEVICE / "tools/verify-hal-elf.py", vendor, tree / "system"],
                   check=True)
    services = []
    for folder in (tree / "system/etc/init", vendor / "etc/init"):
        for src in folder.rglob("*.rc"):
            services.extend(re.findall(r"^service\s+(\S+)\s+(\S+)", src.read_text(), re.M))
    for name in ("charger", "bugreport", "time_daemon", "rmt_storage", "per_mgr", "per_proxy",
                 "irsc_util", "qseecomd", "qcamerasvr", "ril-daemon", "vfmService", "fps_hal",
                 "wcnss-service-sh02j", "sh02j-bluetooth-hal", "sh02j-felica-init"):
        binaries = [exe for service, exe in services if service == name]
        require(len(binaries) == 1, f"Expected one service {name}, found {binaries}")
        exe = binaries[0]
        executable = vendor / exe[8:] if exe.startswith("/vendor/") else tree / exe.lstrip("/")
        require(executable.is_file(), f"Missing service executable {exe}")
    require(("charger", "/system/bin/charger") in services, "Incorrect charger service")
    # Filename coverage catches omissions, not linker namespace or ABI errors.
    libraries = {p.name for root in (tree, vendor) for p in root.rglob("*.so")}
    binaries = [tree / f for f in SYSTEM_FILES[:4]]
    binaries.extend(p for p in (vendor / "bin").rglob("*") if p.is_file() and not p.is_symlink())
    checked = 0
    for binary in binaries:
        with binary.open("rb") as src:
            if src.read(4) != b"\x7fELF":
                continue
        dynamic = command("readelf", "-d", binary, env={**os.environ, "LC_ALL": "C"})
        needed = set(re.findall(r"Shared library: \[(.*?)\]", dynamic))
        require(needed <= libraries, f"Missing direct dependencies for {binary}: {needed - libraries}")
        checked += 1
    print(f"Verified direct dependency filenames for {checked} ELF files")
    apk = tree / "system/framework/framework-res.apk"
    resources = command(HOST / "aapt2", "dump", "resources", apk)
    for item, value in {"config_enableAutoPowerModes": "true", "config_autoPowerModeUseMotionSensor": "false",
                        "config_screenBrightnessSettingMinimum": "2", "config_screenBrightnessSettingDefault": "128",
                        "config_screenBrightnessDim": "1"}.items():
        require(re.search(r"/" + item + r"\s+\(\) " + value + r"\b", resources), f"Overlay mismatch: {item}")
    profile = command(HOST / "aapt2", "dump", "xmltree", "--file", "res/xml/power_profile.xml", apk)
    for item, value in {"battery.capacity": "2700", "screen.on": "70", "screen.full": "245"}.items():
        require(re.search(f'name="{item}"[^\n]*\n\\s+T: \'{value}\'', profile), f"Power profile mismatch: {item}")
    print("Verified compiled framework-res configuration and power profile")


def verify_boot(vendor):
    boot = PRODUCT / "boot.img"
    data = boot.read_bytes()
    magic, kernel_size, _, ramdisk_size, _, _, _, _, page = struct.unpack_from("<8s8I", data)
    require(magic == b"ANDROID!" and page == 2048 and len(data) <= 64 << 20, "Invalid boot header")
    cmdline = data[64:576].split(b"\0", 1)[0] + data[608:1632].split(b"\0", 1)[0]
    require([arg for arg in cmdline.split() if arg.startswith(b"androidboot.selinux=")]
            == [b"androidboot.selinux=enforcing"], "Expected an enforcing boot image")
    kernel = data[page:page + kernel_size]
    require(kernel == (PRODUCT / "kernel").read_bytes() ==
            (PRODUCT / "obj/KERNEL_OBJ/arch/arm/boot/zImage-dtb").read_bytes(), "Wrong kernel")
    offset = page + ((kernel_size + page - 1) // page) * page
    ramdisk = data[offset:offset + ramdisk_size]
    require(ramdisk == (PRODUCT / "ramdisk.img").read_bytes(), "Wrong ramdisk")
    archive = gzip.decompress(ramdisk)

    def cpio(*args):
        return subprocess.run(["cpio", "--quiet", *args], input=archive,
                              stdout=subprocess.PIPE, check=True).stdout

    listing = cpio("-it").splitlines()
    require(b"init" in listing and not any(b"magisk" in f.lower() for f in listing), "Unexpected ramdisk")
    for name, rel in (("fstab.qcom", "etc/fstab.qcom"), ("ueventd.qcom.rc", "ueventd.rc")):
        require(cpio("-i", "--to-stdout", name) == (vendor / rel).read_bytes(), f"Wrong {name}")
    print(checksum(boot), boot, len(data))
    print("Verified kernel, ramdisk, fstab, ueventd rules and boot image size")


def compare_system(tree, reference, output):
    def inventory(root):
        entries = {}
        for f in root.rglob("*"):
            name = str(f.relative_to(root))
            if f.is_symlink():
                entries[name] = "@" + str(f.readlink())
            elif f.is_file():
                entries[name] = checksum(f)
        return entries

    original, generated = inventory(reference), inventory(tree)
    missing = original.keys() - generated.keys()
    added = generated.keys() - original.keys()
    changed = {f for f in original.keys() & generated.keys() if original[f] != generated[f]}
    with (output / "system-diff.txt").open("w") as report:
        print("path|reference SHA-256 or @target|built SHA-256 or @target", file=report)
        for f in sorted(added | missing | changed):
            print(f, original.get(f, "-"), generated.get(f, "-"), sep="|", file=report)
    print(f"System comparison: {len(original)} original, {len(missing)} removed, "
          f"{len(added)} added, {len(changed)} changed. See system-diff.txt")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reference", type=Path, help="Optional extracted vendor image for inventory comparison")
    parser.add_argument("--reference-system", type=Path, help="Optional extracted system image containing system/")
    parser.add_argument("--vendor-only", action="store_true")
    args = parser.parse_args()
    for ref in (args.reference, args.reference_system):
        require(ref is None or ref.is_dir(), f"Invalid reference directory: {ref}")
    expected = {row.split("|")[1] for row in
                (DEVICE / "proprietary-files.txt").read_text().splitlines()[1:]}
    actual = {str(f.relative_to(BLOBS)) for f in BLOBS.rglob("*") if f.is_symlink() or f.is_file()}
    require(actual == expected, f"Missing or stale proprietary files: {actual ^ expected}")
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output) as directory:
        work = Path(directory).resolve()
        raw, vendor = image("vendor", 1 << 30, args.output, work)
        metadata(raw, vendor, VENDOR_FILES, args.output, True)
        verify_vendor(vendor, args.reference)
        if not args.vendor_only:
            raw, system = image("system", 4 << 30, args.output, work)
            metadata(raw, system, SYSTEM_FILES, args.output, True)
            verify_system(system, vendor)
            verify_boot(vendor)
            shutil.copyfile(PRODUCT / "boot.img", args.output / "boot-enforcing.img")
            if args.reference_system:
                compare_system(system, args.reference_system, args.output)

            names = ("boot-enforcing.img", "system.raw.img", "vendor.raw.img")
            (args.output / "SHA256SUMS").write_text(
                "".join(f"{checksum(args.output / name)}  {name}\n" for name in names))


if __name__ == "__main__":
    main()
