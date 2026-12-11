"""Détection des ports et de la puce, erreurs de connexion, protections."""

from types import SimpleNamespace

import pytest

from metalio_probe import device, ports


def _p(dev, vid=None, pid=None, desc=""):
    return SimpleNamespace(device=dev, description=desc, vid=vid, pid=pid, serial_number="X")


def test_port_listing_prefers_espressif_and_filters_tty(monkeypatch):
    monkeypatch.setattr(ports.sys, "platform", "darwin")
    found = ports.list_ports(lambda: [
        _p("/dev/cu.Bluetooth-Incoming-Port"),
        _p("/dev/tty.usbmodem1101", 0x303A, 0x1001),
        _p("/dev/cu.usbserial-10", 0x1A86, 0x7523, "CH340"),
        _p("/dev/cu.usbmodem1101", 0x303A, 0x1001, "USB JTAG/serial debug unit"),
    ])
    assert [p.device for p in found] == ["/dev/cu.usbmodem1101", "/dev/cu.usbserial-10"]
    assert found[0].is_usb_serial_jtag
    assert ports.pick_candidate(found).device == "/dev/cu.usbmodem1101"


def test_no_automatic_choice_with_two_espressif_ports():
    found = ports.list_ports(lambda: [_p("/dev/cu.a", 0x303A, 0x1001), _p("/dev/cu.b", 0x303A, 0x1001)])
    assert ports.pick_candidate(found) is None


def test_detects_s31(sim_port, connect):
    dev = connect(sim_port())
    info = dev.chip_info()
    assert info["chip_name"] == "ESP32-S31"
    assert info["crystal_mhz"] == 40
    assert dev.security_info()["chip_id"] == 32


def test_flash_identification(sim_port, connect):
    dev = connect(sim_port(jedec=0x1840C8))
    dev.start_stub()
    dev.attach_flash()
    fi = dev.flash_info()
    assert fi["manufacturer"] == "GigaDevice"
    assert fi["size_bytes"] == 16 * 1024 * 1024
    assert fi["sfdp_signature_ok"]


def test_silent_device_gives_download_mode_advice(sim_port):
    with pytest.raises(device.ConnectError) as e:
        device.ReadOnlyDevice.connect(sim_port(silent=True), connect_mode="no-reset", attempts=1)
    assert "mode téléchargement" in str(e.value)


def test_missing_port_is_explained():
    with pytest.raises(device.ConnectError) as e:
        device.ReadOnlyDevice.connect("/dev/cu.inexistant-metalio", connect_mode="no-reset", attempts=1)
    assert "introuvable" in str(e.value) or "Connexion impossible" in str(e.value)


def test_other_chip_refused(sim_port):
    with pytest.raises((device.WrongChipError, device.ConnectError)) as e:
        device.ReadOnlyDevice.connect(sim_port(chip_id=9), connect_mode="no-reset", attempts=1)
    assert "ESP32-S31" in str(e.value) or "S3" in str(e.value)


def test_secure_download_mode_stops_extraction(sim_port, connect):
    dev = connect(sim_port(secure_download=True))
    assert dev.secure_download_mode
    ok, msg = dev.start_stub()
    assert not ok and "sécurisé" in msg
    with pytest.raises(device.ProtectionError):
        dev.read_flash(0, 4096)
    with pytest.raises(device.ProtectionError):
        dev.efuses()


def test_security_flags_reported(sim_port, connect):
    dev = connect(sim_port(secure_boot=True, flash_crypt_cnt=1))
    si = dev.security_info()
    assert si["parsed_flags"]["SECURE_BOOT_EN"] is True
    assert si["flash_crypt_cnt"] == 1


def test_toolchain_check_passes_here():
    assert device.check_toolchain() == []
