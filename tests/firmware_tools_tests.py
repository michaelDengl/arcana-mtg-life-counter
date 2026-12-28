"""Exercise backup validation without opening a device or touching real backups."""
import importlib.util
import io
import json
import pathlib
import tempfile
import struct
import unittest
import zipfile
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("knob_device", pathlib.Path(__file__).parents[1] / "tools/knob_device.py")
device = importlib.util.module_from_spec(spec)
spec.loader.exec_module(device)


class BackupTests(unittest.TestCase):
    def test_ota_layout_preserves_profile_storage(self):
        entries = [("nvs", 1, 2, 0x9000, 0x6000), ("phy_init", 1, 1, 0xF000, 0x1000),
                   ("ota_0", 0, 0x10, 0x10000, 0x370000), ("ota_1", 0, 0x11, 0x380000, 0x370000),
                   ("otadata", 1, 0, 0x6F0000, 0x2000), ("storage", 1, 0x82, 0x710000, 0x8F0000)]
        def encode(values):
            return b"".join(struct.pack("<HBBII16sI", 0x50AA, kind, subtype, offset, size, label.encode(), 0)
                            for label, kind, subtype, offset, size in values)
        self.assertTrue(device.firmware_layout(encode(entries)))
        broken = list(entries)
        broken[-1] = ("storage", 1, 0x82, 0x720000, 0x8E0000)
        with self.assertRaises(RuntimeError):
            device.firmware_layout(encode(broken))
        with self.assertRaises(RuntimeError):
            device.firmware_layout(encode(entries + [entries[0]]))
        legacy = entries[:2] + [("factory", 0, 0, 0x10000, 0x700000), entries[-1]]
        self.assertFalse(device.firmware_layout(encode(legacy)))

    def test_backup_requires_matching_device_size_and_hash(self):
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "backup.bin"
            path.write_bytes(b"\xff" * device.FLASH_SIZE)
            metadata = {"chip": "esp32s3", "mac": "00:11:22:33:44:55",
                        "size": device.FLASH_SIZE, "sha256": device.digest(path), "verified": True}
            sidecar = path.with_suffix(".json")
            sidecar.write_text(json.dumps(metadata), encoding="utf-8")
            self.assertEqual(device.validate_backup(path, metadata["mac"]), path.resolve())
            with self.assertRaises(RuntimeError):
                device.validate_backup(path, "aa:bb:cc:dd:ee:ff")
            metadata["verified"] = False
            sidecar.write_text(json.dumps(metadata), encoding="utf-8")
            with self.assertRaises(RuntimeError):
                device.validate_backup(path, metadata["mac"])
            metadata["verified"] = True
            sidecar.write_text(json.dumps(metadata), encoding="utf-8")
            with path.open("r+b") as stream:
                stream.write(b"corrupt")
            with self.assertRaises(RuntimeError):
                device.validate_backup(path, metadata["mac"])
            path.write_bytes(b"short")
            with self.assertRaises(RuntimeError):
                device.validate_backup(path, metadata["mac"])


class FactoryInstallerTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = pathlib.Path(self.directory.name)
        self.backup = self.root / "factory.bin"
        self.backup.write_bytes(b"factory")

    def test_port_selection_installs_automatically_after_backup(self):
        with (patch.object(device, "prepare_factory_firmware", return_value=("0.17.10", self.root)),
              patch.object(device, "choose_port", return_value="COM7"),
              patch.object(device, "backup", return_value=self.backup) as backup,
              patch.object(device, "install") as install,
              patch("builtins.input") as extra_prompt):
            device.install_new()
        backup.assert_called_once_with("COM7")
        install.assert_called_once_with("COM7", self.backup, initialize_storage=True, build=self.root)
        extra_prompt.assert_not_called()

    def test_failed_backup_prevents_automatic_installation(self):
        with (patch.object(device, "prepare_factory_firmware", return_value=("0.17.10", self.root)),
              patch.object(device, "choose_port", return_value="COM7"),
              patch.object(device, "backup", side_effect=RuntimeError("Incomplete flash backup.")),
              patch.object(device, "install") as install):
            with self.assertRaisesRegex(RuntimeError, "Incomplete flash backup"):
                device.install_new()
        install.assert_not_called()

    def test_existing_arcana_in_the_second_slot_blocks_factory_install(self):
        header = bytearray(112)
        header[0] = 0xE9
        struct.pack_into("<I", header, 32, 0xABCD5432)
        header[48:54] = b"0.17.6"
        header[80:86] = b"arcana"
        with self.backup.open("r+b") as image:
            image.seek(0x380000)
            image.write(header)
        with (patch.object(device, "prepare_factory_firmware", return_value=("0.17.10", self.root)),
              patch.object(device, "choose_port", return_value="COM7"),
              patch.object(device, "backup", return_value=self.backup),
              patch.object(device, "install") as install,
              patch("builtins.input") as extra_prompt):
            with self.assertRaisesRegex(RuntimeError, "already on this knob"):
                device.install_new()
        extra_prompt.assert_not_called()
        install.assert_not_called()

    def test_release_download_validates_and_reuses_cached_firmware(self):
        version = "0.17.10"
        source = self.root / "src/core"
        source.mkdir(parents=True)
        (source / "AppInfo.hpp").write_text(f'version="{version}";', encoding="utf-8")
        files = {
            "firmware.bin": b"app", "bootloader.bin": b"bootloader",
            "partitions.bin": b"partitions", "ota_data_initial.bin": b"ota data",
            "flasher_args.json": b"{}",
        }
        with zipfile.ZipFile(buffer := io.BytesIO(), "w") as archive:
            for name, data in files.items():
                archive.writestr(f"{device.USB_PAYLOAD}/{name}", data)
            manifest = {"version": version, "board": "jc3636k718", "layout": "arcana-ota-v1",
                        "sha256": {name: device.hashlib.sha256(data).hexdigest()
                                   for name, data in files.items()}}
            archive.writestr(f"{device.USB_PAYLOAD}/{device.USB_MANIFEST}", json.dumps(manifest))
        buffer.seek(0)
        with (patch.object(device, "ROOT", self.root),
              patch.object(device.urllib.request, "urlopen", return_value=buffer) as download,
              patch.object(device, "flash_images", return_value=([], True, {0x6F0000})),
              patch.object(device, "arcana_app_version", return_value=version)):
            _, build = device.prepare_factory_firmware()
            self.assertEqual(device.prepare_factory_firmware(), (version, build))
            download.assert_called_once()
            self.assertIn(f"/v{version}/{device.USB_ASSET}", download.call_args.args[0])
            (build / "firmware.bin").write_bytes(b"changed")
            with self.assertRaisesRegex(RuntimeError, "checksum mismatch"):
                device.prepare_factory_firmware()


if __name__ == "__main__":
    unittest.main()
