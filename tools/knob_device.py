"""Read-only identification/backup and guarded ARCANA installation. Requires esptool 4.9."""
import argparse
import datetime
import hashlib
import io
import json
import pathlib
import re
import subprocess
import struct
import sys
import tempfile
import urllib.request
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "build-esp32/jc3636k718"
FLASH_SIZE = 16 * 1024 * 1024
USB_ASSET = "arcana-jc3636k718-usb.zip"
USB_PAYLOAD = "usb-firmware"
USB_MANIFEST = "manifest.json"
USB_FILES = ("bootloader.bin", "partitions.bin", "firmware.bin", "ota_data_initial.bin",
             "flasher_args.json")
USB_ARCHIVE_LIMIT = 8 * 1024 * 1024


def esptool(port, *args, capture=False, reset=True):
    command = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", port,
               "--baud", "460800", "--after", "hard_reset" if reset else "no_reset", *map(str, args)]
    result = subprocess.run(command, check=True, text=True,
                            stdout=subprocess.PIPE if capture else None,
                            stderr=subprocess.STDOUT if capture else None)
    return result.stdout or ""


def identify(port):
    information = esptool(port, "flash_id", capture=True)
    print(information)
    match = re.search(r"MAC:\s*([0-9a-f:]{17})", information, re.I)
    if not match or not re.search(r"Detected flash size:\s*16MB", information):
        raise RuntimeError("Expected an ESP32-S3 with 16 MB flash; refusing to write.")
    security = esptool(port, "get_security_info", capture=True)
    print(security)
    if "Secure Boot: Disabled" not in security or "Flash Encryption: Disabled" not in security:
        raise RuntimeError("Cannot confirm unsecured flash; no writes will be attempted.")
    return match[1].lower()


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def backup(port):
    mac = identify(port)
    directory = ROOT / "backups"
    directory.mkdir(exist_ok=True)
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    path = directory / f"jc3636k718-{mac.replace(':', '')}-{stamp}.bin"
    if path.exists():
        raise RuntimeError("Backup already exists; refusing to overwrite it.")
    esptool(port, "read_flash", "0", hex(FLASH_SIZE), path)
    if path.stat().st_size != FLASH_SIZE:
        raise RuntimeError("Incomplete flash backup.")
    # Compare the backup with flash before allowing it to authorize an installation.
    esptool(port, "verify_flash", "0", path)
    metadata = {"chip": "esp32s3", "mac": mac, "size": FLASH_SIZE,
                "sha256": digest(path), "verified": True, "created_utc": stamp}
    path.with_suffix(".json").write_text(json.dumps(metadata, indent=2), encoding="utf-8")
    print(f"Verified factory backup: {path}")
    return path


def validate_backup(path, mac):
    path = path.resolve(strict=True)
    metadata = json.loads(path.with_suffix(".json").read_text(encoding="utf-8"))
    if (metadata.get("chip") != "esp32s3" or metadata.get("mac") != mac
            or metadata.get("verified") is not True or metadata.get("size") != FLASH_SIZE
            or path.stat().st_size != FLASH_SIZE or metadata.get("sha256") != digest(path)):
        raise RuntimeError("A complete, verified backup of this exact device is required.")
    return path


def firmware_layout(table):
    entries = {}
    for start in range(0, len(table) - 31, 32):
        magic, kind, subtype, offset, size, label, flags = struct.unpack_from("<HBBII16sI", table, start)
        if magic != 0x50AA:
            break
        name = label.rstrip(b"\x00").decode("ascii")
        if name in entries:
            raise RuntimeError("Duplicate partition")
        entries[name] = (kind, subtype, offset, size)
    fixed = {"nvs": (1, 2, 0x9000, 0x6000), "phy_init": (1, 1, 0xF000, 0x1000),
             "storage": (1, 0x82, 0x710000, 0x8F0000)}
    ota = {**fixed, "ota_0": (0, 0x10, 0x10000, 0x370000),
           "ota_1": (0, 0x11, 0x380000, 0x370000), "otadata": (1, 0, 0x6F0000, 0x2000)}
    legacy = {**fixed, "factory": (0, 0, 0x10000, 0x700000)}
    if entries == ota:
        return True
    if entries == legacy:
        return False
    raise RuntimeError("Unexpected partition layout; profile storage must stay unchanged")


def flash_images(build):
    manifest = json.loads((build / "flasher_args.json").read_text(encoding="utf-8"))
    ota = firmware_layout((build / "partitions.bin").read_bytes())
    expected_offsets = {0x0, 0x8000, 0x10000}
    offsets = set(int(offset, 0) for offset in manifest["flash_files"])
    if (offsets not in (expected_offsets, expected_offsets | ({0x6F0000} if ota else set()))
            or manifest.get("extra_esptool_args", {}).get("chip") != "esp32s3"
            or manifest.get("flash_settings", {}).get("flash_size") != "16MB"):
        raise RuntimeError("Unexpected firmware chip, flash size or partition layout.")
    images = []
    # PlatformIO's SCons builder emits these names; IDF's JSON uses CMake names.
    platformio_images = {0x0: "bootloader.bin", 0x8000: "partitions.bin", 0x10000: "firmware.bin"}
    if ota:
        platformio_images[0x6F0000] = "ota_data_initial.bin"
    for offset in manifest["flash_files"]:
        address = int(offset, 0)
        if address not in platformio_images:
            raise RuntimeError("Unexpected flash image offset.")
        path = (build / platformio_images[address]).resolve(strict=True)
        if not path.is_relative_to(build.resolve()):
            raise RuntimeError("Unexpected firmware artifact path.")
        limit = {0x0: 0x8000, 0x8000: 0x9000, 0x10000: 0x380000 if ota else 0x710000, 0x6F0000: 0x6F2000}[address]
        if path.stat().st_size == 0 or address + path.stat().st_size > limit:
            raise RuntimeError("Firmware artifact exceeds the application region.")
        images += [offset, path]
    if not images:
        raise RuntimeError("No firmware artifacts found.")
    return images, ota, offsets


def install(port, backup_path, initialize_storage, build=BUILD):
    mac = identify(port)
    validate_backup(backup_path, mac)
    images, ota, offsets = flash_images(build)
    # Explicit first-install option only. Subsequent updates preserve the device profile and existing storage.
    if initialize_storage:
        esptool(port, "erase_region", "0x9000", "0x7000", reset=False)
        esptool(port, "erase_region", "0x710000", "0x8f0000", reset=False)
    if ota and 0x6F0000 not in offsets:
        # Select the USB-installed slot without touching NVS or device-name storage.
        esptool(port, "erase_region", "0x6f0000", "0x2000", reset=False)
    esptool(port, "write_flash", "--flash_size", "16MB", *images, reset=False)
    esptool(port, "verify_flash", *images)
    print("Firmware written and verified. Restart the knob and check screen, touch and rotation.")


def arcana_app_version(path, offset=0):
    with path.open("rb") as firmware:
        firmware.seek(offset)
        header = firmware.read(112)
    if (header[:1] == b"\xe9" and header[32:36] == b"\x32\x54\xcd\xab"
            and header[80:112].split(b"\0", 1)[0] == b"arcana"):
        return header[48:80].split(b"\0", 1)[0].decode("ascii", errors="replace")
    return None


def source_version():
    info = (ROOT / "src/core/AppInfo.hpp").read_text(encoding="utf-8")
    return re.search(r'version="([0-9]+\.[0-9]+\.[0-9]+)"', info)[1]


def verify_usb_package(build, expected_version=None):
    manifest = json.loads((build / USB_MANIFEST).read_text(encoding="utf-8"))
    version = manifest.get("version")
    checksums = manifest.get("sha256", {})
    if (manifest.get("board") != "jc3636k718" or manifest.get("layout") != "arcana-ota-v1"
            or not isinstance(version, str) or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version)
            or (expected_version is not None and version != expected_version)
            or not isinstance(checksums, dict) or set(checksums) != set(USB_FILES)):
        raise RuntimeError("The USB firmware manifest does not match this board or version.")
    for name, checksum in checksums.items():
        if digest(build / name) != checksum:
            raise RuntimeError(f"USB firmware checksum mismatch: {name}")
    _, ota, offsets = flash_images(build)
    if not ota or 0x6F0000 not in offsets or arcana_app_version(build / "firmware.bin") != version:
        raise RuntimeError(f"Expected ARCANA {version} USB firmware with both OTA slots and initial OTA data.")
    return version


def cache_factory_firmware(version, destination):
    url = ("https://github.com/michaelDengl/arcana-mtg-life-counter/releases/download/"
           f"v{version}/{USB_ASSET}")
    print(f"Downloading prebuilt ARCANA {version} USB firmware from GitHub.", flush=True)
    with urllib.request.urlopen(url, timeout=30) as response:
        data = response.read(USB_ARCHIVE_LIMIT + 1)
    if len(data) > USB_ARCHIVE_LIMIT:
        raise RuntimeError("The USB firmware download exceeds the expected size.")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with (zipfile.ZipFile(io.BytesIO(data)) as archive,
          tempfile.TemporaryDirectory(dir=destination.parent) as temporary):
        staged = pathlib.Path(temporary) / USB_PAYLOAD
        staged.mkdir()
        for name in (*USB_FILES, USB_MANIFEST):
            member = archive.getinfo(f"{USB_PAYLOAD}/{name}")
            if not 0 < member.file_size <= USB_ARCHIVE_LIMIT:
                raise RuntimeError(f"Unexpected size for USB firmware file: {name}")
            (staged / name).write_bytes(archive.read(member))
        verify_usb_package(staged, version)
        try:
            staged.rename(destination)
        except OSError:
            if not destination.is_dir():
                raise


def prepare_factory_firmware():
    bundled = ROOT / USB_PAYLOAD
    if bundled.is_dir():
        return verify_usb_package(bundled), bundled
    version = source_version()
    cached = ROOT / ".tools" / "usb-releases" / version
    if not cached.is_dir():
        cache_factory_firmware(version, cached)
    return verify_usb_package(cached, version), cached


def choose_port():
    from serial.tools.list_ports import comports
    ports = sorted(comports())
    if not ports:
        raise RuntimeError("No serial port found. Turn USB HID off in factory Settings, restart the knob, and reconnect a USB data cable.")
    for index, port in enumerate(ports, start=1):
        print(f"  {index}. {port.device} - {port.description}")
    choice = input("Select the knob's port number: ").strip()
    if not choice.isdecimal() or not 1 <= int(choice) <= len(ports):
        raise RuntimeError("Select one of the listed port numbers.")
    return ports[int(choice) - 1].device


def install_new():
    version, build = prepare_factory_firmware()
    print(f"ARCANA {version} USB setup for a factory-new Guition JC3636K718.")
    print("Connect one knob by USB. In the factory Settings, turn HID off and restart the knob.")
    port = choose_port()
    saved = backup(port)
    if any(arcana_app_version(saved, offset) is not None for offset in (0x10000, 0x380000)):
        raise RuntimeError("ARCANA is already on this knob. Use its Wi-Fi Update menu. Older ARCANA installations can use the profile-preserving USB procedure in firmware/README.md.")
    print(f"Installing on {port} replaces its factory software and settings. Keep the verified backup in {saved.parent}.")
    if input("Confirm this is the factory-new Guition knob. Type INSTALL to continue: ").strip() != "INSTALL":
        print("Installation cancelled. The backup has been kept.")
        return
    install(port, saved, initialize_storage=True, build=build)
    print("For future updates, use Update on the ARCANA startup screen.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["ports", "inspect", "backup", "flash", "install-new"])
    parser.add_argument("--port")
    parser.add_argument("--backup", type=pathlib.Path)
    parser.add_argument("--initialize-storage", action="store_true",
                        help="First installation only: erase ARCANA storage after validating factory backup")
    args = parser.parse_args()
    if args.action == "ports":
        from serial.tools.list_ports import comports
        for port in comports():
            print(port.device, port.description, port.hwid)
        return
    if args.action == "install-new":
        if args.port or args.backup or args.initialize_storage:
            parser.error("install-new selects a port, creates a backup, and asks for confirmation interactively")
        install_new()
        return
    if not args.port:
        parser.error("--port is required")
    if args.action == "inspect":
        identify(args.port)
    elif args.action == "backup":
        backup(args.port)
    else:
        if not args.backup:
            parser.error("--backup must name the verified factory backup")
        install(args.port, args.backup, args.initialize_storage)


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, ValueError, KeyError, subprocess.CalledProcessError,
            zipfile.BadZipFile) as error:
        sys.exit(str(error))
    except (EOFError, KeyboardInterrupt):
        sys.exit("Installation stopped. Keep any backup created for this knob.")
