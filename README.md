# Device configuration for Sharp AQUOS EVER (SH-02J)

Sharp announced the AQUOS EVER SH-02J (`sh02j`) for NTT docomo in October 2016.
It shipped with Android 6.0.1 and received an update to Android 8.0.0.

| Basic                   | Spec Sheet                                       |
| :---------------------- | :----------------------------------------------- |
| Chipset                 | Qualcomm MSM8937 Snapdragon 430                  |
| CPU                     | Octa-core Cortex-A53 (4 x 1.4 GHz + 4 x 1.1 GHz) |
| GPU                     | Adreno 505                                       |
| Memory                  | 2 GB                                             |
| Shipped Android version | 6.0.1 (upgradable to 8.0.0)                      |
| Storage                 | 16 GB                                            |
| MicroSD                 | Up to 256 GB                                     |
| Battery                 | 2700 mAh (non-removable)                         |
| Display                 | 720 x 1280 pixels, 5.0" IGZO LCD                 |
| Rear camera             | 13.1 MP                                          |
| Front camera            | 5.0 MP                                           |

## Status

- Boots LineageOS 18.1 (`userdebug`, SELinux enforcing, unencrypted `userdata`).
- Display (HWC2), Wi-Fi, audio, modem/RIL, fingerprint, NFC/FeliCa, thermal and offline charging are wired up.
- Hardware OMX codecs (`vendor.media.omx=0`) and the Sharp SHUB sensors HAL are disabled.

## Quick start

Copy [local_manifest.xml](local_manifest.xml) to `.repo/local_manifests/sh02j.xml`
in an initialized LineageOS 18.1 checkout, then point `STOCK_SYSTEM_P33` and
`STOCK_VENDOR_P32` at raw dumps of the stock 03.00.08 system and vendor partitions.

```bash
mkdir -p .repo/local_manifests
cp local_manifest.xml .repo/local_manifests/sh02j.xml
repo sync -c -j6
device/sharp/sh02j/apply-patches.sh
device/sharp/sh02j/extract-files.sh --system-img "$STOCK_SYSTEM_P33" \
    --vendor-img "$STOCK_VENDOR_P32"
export MKE2FS_CONFIG="$PWD/out/host/linux-x86/bin/mke2fs.conf"
source build/envsetup.sh
lunch lineage_sh02j-userdebug
mka -j6 bootimage systemimage vendorimage
```

See [BUILD.md](BUILD.md) for prerequisites, extraction options and image verification.
