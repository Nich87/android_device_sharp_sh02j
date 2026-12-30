#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check SH-02J HAL ELF dependencies against an extracted Android 11 image."""
import argparse
import filecmp
import functools
import os
from pathlib import Path
import re
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
product = Path(__file__).resolve().parents[4] / 'out/target/product/sh02j'
parser.add_argument('vendor', nargs='?', type=Path, default=product / 'vendor')
parser.add_argument('system', nargs='?', type=Path, default=product / 'system')
args = parser.parse_args()
vendor, system = args.vendor, args.system
vndk = system / 'apex/com.android.vndk.current'
llndk = set((vndk / 'etc/llndk.libraries.30.txt').read_text().split())
llndk.add('libdl_android.so')  # linkerconfig generator/variableloader.cc
runtime = system / 'apex/com.android.runtime/lib/bionic'
hal = """
bin/boringssl_self_test32
bin/vndservicemanager
bin/pm-service
bin/pm-proxy
lib/libperipheral_client.so
lib/libacdbloader.so
bin/toybox_vendor
bin/hw/android.hardware.health@2.1-service
bin/hw/android.hardware.cas@1.2-service
bin/hw/android.hardware.drm@1.3-service.sh02j
bin/hw/android.hardware.configstore@1.1-service
bin/hw/android.hardware.lights-service.sh02j
bin/hw/android.hardware.vibrator-service.sh02j
bin/hw/android.hardware.power-service.sh02j
bin/hw/android.hardware.thermal@2.0-service.qti
bin/hw/android.hardware.memtrack@1.0-service
lib/hw/android.hardware.memtrack@1.0-impl.so
lib/hw/memtrack.msm8937.so
bin/hw/android.hardware.audio.service
lib/hw/android.hardware.audio@6.0-impl.so
lib/hw/android.hardware.audio.effect@6.0-impl.so
lib/hw/android.hardware.soundtrigger@2.2-impl.so
lib/hw/audio.primary.msm8937.so
lib/hw/audio.r_submix.default.so
lib/android.hardware.audio.common@6.0-util.so
lib/android.hardware.audio.common-util.so
lib/libeffects.so
lib/libeffectsconfig.so
lib/libwifi-hal-ctrl.so
bin/hw/android.hardware.wifi@1.0-service
lib/libwifi-hal.so
lib/libwifi-hal-qcom.so
lib/libcld80211.so
""".split()


def check_compatibility_files():
    system_libs = """
        capture_state_listener-aidl-V1-cpp libaudioclient libaudiofoundation libaudiomanager
        libaudiopolicy libcamera_client libmedia libmedia_codeclist libmediadrm libmediametrics
        libmediautils libnblog libstdc++ libvibrator
    """.split()
    v28 = Path(__file__).resolve().parents[4] / (
        'prebuilts/vndk/v28/arm/binder32/arch-arm-armv7-a-neon/shared/vndk-sp')
    for source, dest, names in (
            (system / 'lib', '', system_libs),
            (system / 'apex/com.android.art.release/lib', '', ['libandroidicu', 'libicui18n', 'libicuuc']),
            (vndk / 'lib', 'oreo-compat', ['libgui']),
            (system / 'lib', 'oreo-compat/ims', ['libbinder', 'libstagefright_foundation']),
            (v28, '', ['libhidltransport', 'libhwbinder'])):
        for name in names:
            so = name + '.so'
            if not filecmp.cmp(source / so, vendor / 'lib' / dest / so, shallow=False):
                raise SystemExit(f'Unexpected vendor copy of {so}')
    shim = vendor / 'lib/libandroid.so'
    symbols = subprocess.check_output(['readelf', '-W', '--dyn-syms', shim], text=True)
    expected = set("""
        AAssetManager_fromJava AAssetManager_open AAsset_close AAsset_read ANativeWindow_lock
        ANativeWindow_setBuffersGeometry ANativeWindow_unlockAndPost android_getaddrinfofornetwork
        android_setsocknetwork
    """.split())
    if elf(shim)[1] != expected or set(re.findall(r'(\w+)@@LIBANDROID\b', symbols)) != expected:
        raise SystemExit('Unexpected libandroid shim ABI')
    print('Verified 20 platform copies, two VNDK 28 copies and nine LIBANDROID exports')


def check_vendor_search_paths():
    # Both vendor-default and the linked vndk namespace can intercept APEX
    # dependencies. Private per-service directories are outside this search.
    names = {f.name for f in (vndk / 'lib').glob('*.so')} | llndk
    for root in (vendor, vendor / 'odm'):
        for subdir in ('', 'vndk-sp', 'vndk', 'hw', 'egl'):
            for path in (root / 'lib' / subdir).glob('*.so'):
                if path.name in names:
                    raise SystemExit(f'Vendor library shadows VNDK/LLNDK: {path}')
    test = vendor / 'bin/boringssl_self_test32'
    for name in ('libcrypto.so', 'libc++.so'):
        if name not in elf(test)[0] or resolve(name, test) != vndk / 'lib' / name:
            raise SystemExit(f'{test}: expected VNDK 30 {name}')
    primary = vendor / 'lib/hw/audio.primary.msm8937.so'
    needed, exports, _ = elf(primary)
    required = {'libtinycompress.so', 'libaudioroute.so', 'libprocessgroup.so'}
    if 'HMI' not in exports or not required <= set(needed):
        raise SystemExit('Missing CAF primary audio module or dependencies')
    if resolve('libaudioroute.so', primary) != vndk / 'lib/libaudioroute.so':
        raise SystemExit('Expected libaudioroute from the VNDK 30 APEX')
    client = vendor / 'lib/libperipheral_client.so'
    api = {'pm_client_register', 'pm_client_unregister', 'pm_client_connect',
           'pm_client_disconnect', 'pm_client_event_acknowledge', 'pm_show_peripherals',
           'pm_service_shutdown'}
    if elf(client)[1] != api:
        raise SystemExit(f'Unexpected Peripheral Manager ABI: {elf(client)[1] ^ api}')
    for binary in (client, vendor / 'bin/pm-service'):
        if ('libbinder.so' not in elf(binary)[0] or
                resolve('libbinder.so', binary) != vndk / 'lib/libbinder.so'):
            raise SystemExit(f'{binary}: expected VNDK 30 libbinder')


@functools.lru_cache(None)
def elf(path):
    result = subprocess.check_output(['readelf', '-Wd', '--dyn-syms', path],
                                     text=True, env=dict(os.environ, LC_ALL='C'))
    needs = re.findall(r'\(NEEDED\).*?\[([^]]+)\]', result)
    defined, required = set(), set()
    for line in result.splitlines():
        cols = re.sub(r'<OS specific>: [0-9]+', 'IFUNC', line).split()
        if len(cols) < 8 or cols[4] not in ('GLOBAL', 'WEAK'):
            continue
        name = cols[7].split('@')[0]
        if cols[6] != 'UND':
            defined.add(name)
        elif cols[4] != 'WEAK':
            required.add(name)
    return needs, defined, required


def resolve(name, parent):
    # Imported LLNDK implementations have their own system namespace.
    if parent.is_relative_to(system) and not parent.is_relative_to(vndk):
        dirs = (runtime, system / 'lib')
    else:
        dirs = (vendor / 'lib', vndk / 'lib')
        if name in llndk:
            dirs += (runtime, system / 'lib')
    return next((d / name for d in dirs if (d / name).is_file()), None)


def check(path):
    pending, seen, exports, errors = [path], set(), set(), []
    while pending:
        current = pending.pop()
        if current in seen:
            continue
        seen.add(current)
        needed, defined, _ = elf(current)
        exports.update(defined)
        for name in needed:
            found = resolve(name, current)
            if not found or name in ('libhwbinder.so', 'libhidltransport.so'):
                errors.append(f'{current.name} -> {name} missing or legacy HIDL')
            else:
                pending.append(found)
    for node in seen:
        if node.is_relative_to(vendor):
            for missing in sorted(elf(node)[2] - exports):
                errors.append(f'{node.name} needs {missing}')
    print(path.name, len(seen), 'ELFs', 'OK' if not errors else 'FAILED')
    for error in sorted(set(errors)):
        print(' ', error)
    return not errors


if __name__ == '__main__':
    check_compatibility_files()
    check_vendor_search_paths()
    results = [check(vendor / f) for f in hal]
    sys.exit(0 if all(results) else 1)
