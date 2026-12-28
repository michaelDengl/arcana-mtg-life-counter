"""Prepare verified GitHub Release assets from an already built ARCANA image."""
import argparse
import json
from pathlib import Path
import shutil
import zipfile
import knob_device as usb


def package(destination, tag=None):
    version = usb.source_version()
    if tag and tag != "v" + version:
        raise ValueError("Release tag must match the source version")
    build = usb.BUILD
    image = build / "firmware.bin"
    _, ota, offsets = usb.flash_images(build)
    if usb.arcana_app_version(image) != version or not ota or 0x6F0000 not in offsets:
        raise ValueError("Built firmware does not match this release or the required OTA layout")
    destination.mkdir(parents=True, exist_ok=True)
    name = "arcana-jc3636k718.bin"
    shutil.copy2(image, destination / name)
    digest = usb.digest(image)
    manifest = {"version": version, "board": "jc3636k718", "layout": "arcana-ota-v1",
                "size": image.stat().st_size, "sha256": digest, "filename": name}
    (destination / "arcana-jc3636k718.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    hashes = {file: usb.digest(build / file) for file in usb.USB_FILES}
    usb_manifest = {"version": version, "board": manifest["board"], "layout": manifest["layout"],
                    "sha256": hashes}
    usb_archive = destination / usb.USB_ASSET
    with zipfile.ZipFile(usb_archive, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.write(usb.ROOT / "tools/install_new_arcana.bat", "Install ARCANA.bat")
        archive.write(usb.ROOT / "tools/knob_device.py", "tools/knob_device.py")
        for file in usb.USB_FILES:
            archive.write(build / file, f"{usb.USB_PAYLOAD}/{file}")
        archive.writestr(f"{usb.USB_PAYLOAD}/{usb.USB_MANIFEST}", json.dumps(usb_manifest, indent=2))
        archive.writestr("INSTALL.txt", (
            f"ARCANA {version} for the Guition JC3636K718\n\n"
            "1. Extract the complete ZIP. Install Python 3.11 with the Windows Python launcher if needed.\n"
            "2. Connect one factory-new knob by USB. Turn HID off in factory Settings, exit Settings, and restart.\n"
            "3. Double-click Install ARCANA.bat and select the factory-new knob's COM port. The installer backs up\n"
            "   the knob and then replaces its factory software automatically. Keep the verified backup in backups/.\n"
            "The first run installs the USB flashing tool. The firmware is included and already built.\n"
            "Existing ARCANA knobs can use Update over Wi-Fi.\n"
        ))
    (destination / "SHA256SUMS").write_text(
        f"{digest}  {name}\n{usb.digest(usb_archive)}  {usb.USB_ASSET}\n", encoding="ascii")
    print(json.dumps(manifest, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=usb.ROOT / "build/release-assets")
    parser.add_argument("--tag")
    args = parser.parse_args()
    package(args.output, args.tag)
