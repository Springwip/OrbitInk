"""Analyses hors ligne sur des binaires synthétiques."""


import pytest

from metalio_probe import reference, simulation
from metalio_probe.analysis import bootlog, content, images, nvs, partitions
from metalio_probe.analysis.flash import analyse_flash
from metalio_probe.facts import Collection


# --- Partitions ---------------------------------------------------------------

def test_vendor_table_roundtrip():
    t = partitions.parse_table(simulation.partition_table(), 0x8000, 16 * 1024 * 1024)
    assert [p.label for p in t.partitions] == [r[0] for r in reference.VENDOR_PARTITIONS]
    assert t.md5_ok and not t.problems
    assert partitions.compare_with_reference(t, reference.VENDOR_PARTITIONS) == []
    assert t.by_label("font_data").subtype == "0x40"
    assert "ota_0, app, ota_0, 0x80000, 0x500000" in t.to_csv()


def test_corrupted_md5_reported():
    raw = bytearray(simulation.partition_table())
    raw[20] ^= 1  # change un octet de l'étiquette « nvs »
    t = partitions.parse_table(bytes(raw))
    assert t.md5_ok is False and "MD5" in t.problems[0]


def test_overlap_and_alignment_detected():
    parts = [("a", "data", "nvs", 0x9000, 0x6000), ("b", "data", "phy", 0xE000, 0x1000), ("c", "app", "ota_0", 0x81000, 0x1000)]
    t = partitions.parse_table(simulation.partition_table(parts))
    joined = " ".join(t.problems)
    assert "chevauchement" in joined and "64 Ko" in joined


def test_table_found_at_other_offset_and_diff():
    parts = list(reference.VENDOR_PARTITIONS)
    parts[3] = ("model", "data", "spiffs", 0x10000, 0x70000)
    img = bytearray(b"\xff" * 0x20000)
    img[0xA000 : 0xA000 + 0xC00] = simulation.partition_table(parts)
    t = partitions.find_table(bytes(img))
    assert t.offset == 0xA000
    diffs = partitions.compare_with_reference(t, reference.VENDOR_PARTITIONS)
    assert len(diffs) == 1 and diffs[0].startswith("model")


def test_no_table():
    with pytest.raises(partitions.PartitionTableError):
        partitions.find_table(b"\xff" * 0x20000)


# --- Images -------------------------------------------------------------------

def test_app_image_parsed_and_validated_like_esptool():
    from esptool.bin_image import LoadFirmwareImage

    data = simulation.app_image(version="v2.0.90")
    info = images.parse_image(data)
    assert info["valid"] and info["chip_is_s31"]
    assert info["app_desc"]["version"] == "v2.0.90"
    img = LoadFirmwareImage("esp32s31", data)  # le vrai parseur d'esptool accepte notre image
    img.verify()
    assert img.chip_id == 32 and len(img.segments) == 2


def test_corrupted_app_image_detected():
    data = bytearray(simulation.app_image())
    data[100] ^= 0xFF
    info = images.parse_image(bytes(data))
    assert info["valid"] is False


def test_bootloader_found_at_0x2000():
    img = bytearray(b"\xff" * 0x10000)
    bl = simulation.bootloader_image()
    img[0x2000 : 0x2000 + len(bl)] = bl
    off, info = images.find_bootloader(bytes(img))
    assert off == 0x2000 and info["bootloader_desc"]["idf_ver"] == "v6.1.1-sim"


# --- NVS ----------------------------------------------------------------------

def test_nvs_synthetic():
    blob = simulation.nvs_partition([
        ("display", "vcom_mv", "i32", -1380),
        ("wifi", "password", "string", "secret"),
        ("factory_test", "b", "blob", b"\x01\x02" * 50),
    ])
    r = nvs.parse_nvs(blob)
    vals = {(e.namespace, e.key): e.value for e in r.entries}
    assert vals[("display", "vcom_mv")] == -1380
    assert vals[("wifi", "password")] == "secret"
    assert vals[("factory_test", "b")] == b"\x01\x02" * 50
    assert not r.problems


def test_nvs_against_official_espressif_generator(tmp_path):
    pytest.importorskip("esp_idf_nvs_partition_gen")
    csv = tmp_path / "in.csv"
    csv.write_text(
        "key,type,encoding,value\n"
        "display,namespace,,\n"
        "vcom_mv,data,i32,-1380\n"
        "depth,data,u8,2\n"
        "big,data,u64,1234567890123\n"
        "wifi,namespace,,\n"
        "ssid,data,string,MonReseau\n"
        "blob1,data,hex2bin,0102030405060708090a\n"
    )
    out = tmp_path / "nvs.bin"
    import subprocess
    import sys

    res = subprocess.run([sys.executable, "-m", "esp_idf_nvs_partition_gen", "generate", str(csv), str(out), "0x4000"],
                         capture_output=True, text=True)
    assert res.returncode == 0, res.stdout + res.stderr
    r = nvs.parse_nvs(out.read_bytes())
    vals = {(e.namespace, e.key): e.value for e in r.entries}
    assert vals[("display", "vcom_mv")] == -1380
    assert vals[("display", "depth")] == 2
    assert vals[("display", "big")] == 1234567890123
    assert vals[("wifi", "ssid")] == "MonReseau"
    assert vals[("wifi", "blob1")] == bytes.fromhex("0102030405060708090a")
    assert all(e.crc_ok for e in r.entries)
    assert not r.problems


def test_nvs_corruption_detected():
    blob = bytearray(simulation.nvs_partition([("display", "vcom_mv", "i32", -1380)]))
    blob[64 + 32 + 24] ^= 0xFF  # valeur de la 2e entrée
    r = nvs.parse_nvs(bytes(blob))
    assert r.problems and not r.entries[0].crc_ok


# --- Divers ---------------------------------------------------------------------

def test_otadata_active_slot():
    od = content.parse_otadata(simulation.otadata(seq=2), 2)
    assert od["active_slot"] == "ota_1"
    assert content.parse_otadata(b"\xff" * 0x2000, 2)["active_slot"] is None


def test_bootlog_parsing():
    log = (
        "ESP-ROM:esp32s31-20251020\r\nI (25) boot: chip revision: v1.0\r\n"
        "I (30) boot.esp32s31: SPI Flash Size : 16MB\r\n\x1b[0;32mI (90) esp_psram: Found 32MB PSRAM device\x1b[0m\r\n"
        "I (120) app_init: App version:      v2.0.90\r\nI (400) epd: display vcom=-1380 mV\r\n"
        "E (500) i2c: timeout\r\n"
    )
    col = Collection()
    found = bootlog.analyse_bootlog(log, col)
    assert col.get("log.chip_rev") == "v1.0"
    assert col.get("log.psram_found") == "32MB"
    assert col.get("log.vcom") == "-1380"
    assert col.get("log.app_version") == "v2.0.90"
    assert found["error_lines"] == ["E (500) i2c: timeout"]


def test_full_flash_analysis():
    col = Collection()
    detail = analyse_flash(simulation.synthetic_flash(), col)
    assert col.get("bootloader.offset") == "0x2000"
    assert col.get("pt.vs_vendor") == "aucun"
    assert col.get("fw.active_slot") == "ota_0"
    assert "SIMULATION" in col.get("fw.ota_0")
    assert col.get("nvs.vcom.vcom_mv") == -1380
    assert "E0470A14-AF" in col.get("hint.ota_0.ecran")
    assert set(detail["nvs"]["nvs"].namespaces()) >= {"wifi", "display"}


def test_encrypted_flash_is_flagged():
    col = Collection()
    analyse_flash(simulation.synthetic_flash(encrypted=True), col, efuse_encryption=True)
    assert any("chiffrée" in w for w in col.warnings)
    assert any(u.category == "partitions" for u in col.unavailable)
