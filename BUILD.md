# Building LineageOS 18.1 for the SH-02J

## Checkout and patches

Use a dedicated LineageOS checkout. The patches change shared Android projects,
including Bionic, the media framework and init.

Start with the usual LineageOS 18.1 Linux build environment, Repo and Git LFS.
Extraction needs Python 3.10 or newer, Java and `debugfs` from e2fsprogs.
The kernel compiler wrapper uses the checkout's Python 2 prebuilt.
For image verification, add GNU cpio, binutils and the Android SDK build tools
(`apksigner` and `zipalign`) to `PATH`.

Copy [local_manifest.xml](local_manifest.xml) into `.repo/local_manifests/sh02j.xml`
and run these commands in Bash from an empty source directory.

```bash
repo init -u https://github.com/LineageOS/android.git -b lineage-18.1 --git-lfs
mkdir -p .repo/local_manifests
cp local_manifest.xml .repo/local_manifests/sh02j.xml
repo sync -c -j6

d=device/sharp/sh02j
"$d/apply-patches.sh" --check
"$d/apply-patches.sh"
```

The manifest checks out the device tree and the Sharp 3.18 kernel at
`kernel/sharp/msm8937`. [patches/revisions.json](patches/revisions.json)
lists the tested platform revisions.

The script checks the full [series](patches/series) before applying changes
and skips patches already applied. Use `--revert` to remove them. The optional
`system/apex` patch sends `apexd-bootstrap` output to the kernel log. Include
`--optional` when applying or reverting that patch.

## Proprietary files

Use the original SH-02J 03.00.08 firmware. Set `STOCK_SYSTEM_P33` and
`STOCK_VENDOR_P32` to the raw ext4 images of the system and vendor partitions.
The extractor reads them with `debugfs` without mounting either image.

```bash
"$d/extract-files.sh" --system-img "$STOCK_SYSTEM_P33" --vendor-img "$STOCK_VENDOR_P32"
```

For unpacked filesystems, use one of the following commands. Each partition
root must contain its own `bin/`, `etc/` and `lib/` directories.

```bash
"$d/extract-files.sh" --stock-root "$STOCK_ROOT"  # contains system/ and vendor/
"$d/extract-files.sh" --system "$SYSTEM_DIR" --vendor "$VENDOR_DIR"
```

[proprietary-files.txt](proprietary-files.txt) lists the source, destination
and SHA-256 of each file before fixups. Extraction updates the stock XML and
init scripts, adapts the Sony NFC libraries and adds the Android 11 process
observer callback to NfcFn. The build signs NfcFn with the platform key and
preserves the MobileFeliCaClient signature.

Successful extraction replaces `vendor/sharp/sh02j/proprietary/` and generates
the vendor makefiles. Replacing an existing directory requires
`renameat2(RENAME_EXCHANGE)` support. Keep the generated tree private.
Run `"$d/setup-makefiles.sh"` to regenerate just the build files.

## Build and verify

Use the Android mke2fs configuration to avoid unsupported host ext4 defaults.
When moving the kernel source, start with a fresh
`out/target/product/sh02j/obj/KERNEL_OBJ` directory to drop stale paths.

```bash
export MKE2FS_CONFIG="$PWD/out/host/linux-x86/bin/mke2fs.conf"
source build/envsetup.sh
lunch lineage_sh02j-userdebug
mka -j6 sepolicy_tests treble_sepolicy_tests_{26..29}.0 \
    bootimage systemimage vendorimage check-vintf-all
python3 device/sharp/sh02j/tools/verify-images.py "$HOME/sh02j-verified"
```

The verifier checks the boot header, kernel, ramdisk, file modes, SELinux
labels, init scripts and HAL dependencies. It writes `boot-enforcing.img`,
`system.raw.img`, `vendor.raw.img`, `SHA256SUMS` and logs to the output
directory. Use `--reference` and `--reference-system` to compare against
extracted vendor and system images. The system image root contains `system/`.

Build `bootimage` and `vendorimage` in the same invocation. Building the
vendor modules can regenerate the kernel and leave an older kernel in
`boot.img`. Keep the system and vendor images together for matching SELinux
policy and linker dependencies.

The device uses a separate recovery partition and unencrypted ext4 userdata.
The bootloader expects a 32-bit ARM `zImage` with the DL96 device tree
appended. The kernel configuration is `lynx_dl96_defconfig`.

## SELinux

The boot command line sets `androidboot.selinux=enforcing`. The userdebug
build retains the upstream permissive `su` and `backuptool` domains.
The board keeps neverallow checks enabled. Android 11 builds the public and
private platform policy into `system_ext`. Vendor policy covers the HALs,
legacy daemons and their entry points.

The NFC HAL and app share `/vendor/etc/libnfc-sony.conf`, labeled
`vendor_configs_file`. The legacy system path links to this file. The FeliCa
helper runs in its own domain. System init prepares the app directories and
vendor init restores labels under `/data/vendor`.

## HALs and subsystems

The device uses 32-bit Binder and targets framework compatibility level 1.
Keep the Android 11 VNDK search paths free of stock Oreo libraries.
[compat/Android.mk](compat/Android.mk) installs selected compatibility
libraries. `TARGET_LD_SHIM_LIBS` in [BoardConfig.mk](BoardConfig.mk) limits
private display, location and IMS dependencies to the executables that need
them.

| Subsystem | Implementation |
| :-------- | :------------- |
| Display | CAF HWC2, stock gralloc and Configstore 1.1 |
| Lights | AIDL, LCD backlight and the first AN32180A RGB bank |
| Vibrator | AIDL, QPNP timed output without amplitude control |
| Power | AIDL with libperfmgr, enabled after init configures both CPU clusters |
| Thermal | CAF 2.0, MSM8937 sensor table for SoC ID 294 |
| Memtrack | HIDL 1.0 with the CAF KGSL debugfs reader |
| Audio | CAF primary HAL, audio and effects 6.0, SoundTrigger 2.2 |
| Wi-Fi | HIDL 1.4, qcwcn, stock WCNSS calibration and supplicant |

The Wi-Fi HAL loads `pronto_wlan.ko` under the module name `wlan`.
The stock WCNSS service uses QMI and keeps calibration data in
`/data/misc/wifi`.

Audio uses the stock mixer paths, XML policy and ACDB loader. Compressed
offload is disabled with `audio.offload.disable=1`. Hardware OMX remains
disabled with `vendor.media.omx=0` because the stock codec service crashes
during node allocation. The device manifest omits the Sharp SHUB sensors HAL.

The peripheral manager and proxy communicate over `/dev/vndbinder`.
The manager holds a kernel vote for each active subsystem. The proxy keeps
the modem active and acknowledges state changes. Build both services with
the matching `libperipheral_client`. To run the host tests for votes and
callbacks, use the following commands from the checkout root.

```bash
pm=device/sharp/sh02j/peripheral
c++ -std=c++17 -pthread -Wall -Wextra -Werror -I"$pm" -I"$pm/include" \
    "$pm/Subsystem.cpp" "$pm/tests/SubsystemTest.cpp" -o "${TMPDIR:-/tmp}/sh02j-pm-test"
"${TMPDIR:-/tmp}/sh02j-pm-test"
```
