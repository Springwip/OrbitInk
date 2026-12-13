"""La garde bloque toute opération pouvant modifier l'appareil."""

import struct
import subprocess
import sys

import pytest
from esptool.targets.esp32s31 import ESP32S31ROM

from metalio_probe import console, ports, safety
from metalio_probe.safety import ReadOnlyViolation, check_packet

S31 = "ESP32-S31"


def pkt(op, data=b""):
    return struct.pack("<BBHI", 0, op, len(data), 0) + data


def wr(addr, value, mask=0xFFFFFFFF):
    return pkt(0x09, struct.pack("<IIII", addr, value, mask, 0))


def test_constants_match_esptool():
    assert safety.S31_EFUSE_BLOCK[0] == ESP32S31ROM.EFUSE_BASE
    assert safety.S31_SPI_REG_BASE == ESP32S31ROM.SPI_REG_BASE
    assert safety.S31_SPI_USR2_REG == ESP32S31ROM.SPI_REG_BASE + ESP32S31ROM.SPI_USR2_OFFS
    assert safety.S31_LP_WDT_BASE == ESP32S31ROM.DR_REG_LP_WDT_BASE
    assert safety.S31_UART_DATE_REG == ESP32S31ROM.UART_DATE_REG_ADDR
    assert {ESP32S31ROM.RTC_CNTL_WDTCONFIG0_REG, ESP32S31ROM.RTC_CNTL_WDTCONFIG1_REG,
            ESP32S31ROM.RTC_CNTL_WDTWPROTECT_REG, ESP32S31ROM.RTC_CNTL_SWD_CONF_REG,
            ESP32S31ROM.RTC_CNTL_SWD_WPROTECT_REG} <= safety.S31_LP_WDT_WRITABLE
    dram = [r for r in ESP32S31ROM.MEMORY_MAP if r[2] == "DRAM"][0]
    assert (dram[0], dram[1]) == safety.S31_SRAM
    from esptool.loader import ESPLoader

    for name, op in ESPLoader.ESP_CMDS.items():
        assert safety.OP_NAMES.get(op) == name, name


@pytest.mark.parametrize("op", [0x02, 0x03, 0x04, 0x10, 0x11, 0x12, 0x19, 0x1C, 0xD0, 0xD1, 0xD3, 0xD4, 0xD7, 0xD9, 0xDA, 0xDB, 0xDC, 0xDE, 0x42, 0xFF])
def test_write_erase_run_ops_refused(op):
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, pkt(op, b"\x00" * 16))
    assert safety.STATE.refused


@pytest.mark.parametrize("op", [0x08, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F, 0x13, 0x14])
def test_read_ops_allowed(op):
    assert check_packet(S31, pkt(op, b"\x00" * 16))


def test_efuse_register_writes_refused():
    for off in (0x0, 0x1CC, 0x1D8, 0xFFC):
        with pytest.raises(ReadOnlyViolation):
            check_packet(S31, wr(0x20715000 + off, 0x5A5A))


def test_unlisted_register_refused():
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, wr(0x60000000, 1))


def test_write_reg_refused_before_identification():
    with pytest.raises(ReadOnlyViolation):
        check_packet(None, wr(safety.S31_LP_WDT_BASE, 0))
    with pytest.raises(ReadOnlyViolation):
        check_packet("ESP32-S3", wr(safety.S31_LP_WDT_BASE, 0))


def _spi_command(cmd):
    check_packet(S31, wr(safety.S31_SPI_USR2_REG, (7 << 28) | cmd))
    check_packet(S31, wr(safety.S31_SPI_CMD_REG, safety.SPI_CMD_USR))


@pytest.mark.parametrize("cmd", [0x9F, 0x05, 0x35, 0x15, 0x5A, 0x4B])
def test_spi_read_commands_allowed(cmd):
    _spi_command(cmd)


@pytest.mark.parametrize("cmd", [0x06, 0x04, 0x01, 0x31, 0x11, 0x02, 0x32, 0x20, 0x52, 0xD8, 0xC7, 0x60, 0x66, 0x99, 0xB9, 0x79, 0xFF, 0x50, 0x42, 0x44])
def test_spi_write_erase_commands_refused(cmd):
    with pytest.raises(ReadOnlyViolation):
        _spi_command(cmd)


def test_spi_trigger_without_command_refused():
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, wr(safety.S31_SPI_CMD_REG, safety.SPI_CMD_USR))


def test_stub_upload_only_to_sram():
    check_packet(S31, pkt(0x05, struct.pack("<IIII", 0x100, 1, 0x1800, 0x2F001000)))
    check_packet(S31, pkt(0x07, struct.pack("<IIII", 4, 0, 0, 0) + b"\x00" * 4))
    check_packet(S31, pkt(0x06, struct.pack("<II", 0, 0x2F0020CA)))
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, pkt(0x07, struct.pack("<IIII", 4, 0, 0, 0) + b"\x00" * 4))
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, pkt(0x05, struct.pack("<IIII", 0x100, 1, 0x1800, 0x40000000)))


def test_read_ack_only_during_read():
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, struct.pack("<I", 4096))
    check_packet(S31, pkt(0xD2, struct.pack("<IIII", 0, 8192, 4096, 64)))
    check_packet(S31, struct.pack("<I", 4096))
    check_packet(S31, struct.pack("<I", 8192))
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, struct.pack("<I", 8192))


def test_malformed_packet_refused():
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, b"\x01\x02\x03")
    with pytest.raises(ReadOnlyViolation):
        check_packet(S31, struct.pack("<BBHI", 0, 0x0A, 99, 0) + b"\x00" * 4)


WRITE_CALLS = [
    ("flash_begin", lambda e: e.flash_begin(4096, 0)),
    ("flash_defl_begin", lambda e: e.flash_defl_begin(4096, 100, 0)),
    ("erase_flash", lambda e: e.erase_flash()),
    ("erase_region", lambda e: e.erase_region(0, 4096)),
    ("run_user_code", lambda e: e.run()),
    ("efuse_write_reg", lambda e: e.write_reg(0x20715000 + 0x1D8, 2)),
    ("write_status", lambda e: e.write_status(0, 2)),
    ("unknown_reg", lambda e: e.write_reg(0x60008000, 1)),
]


@pytest.mark.parametrize("name,call", WRITE_CALLS, ids=[w[0] for w in WRITE_CALLS])
def test_real_esptool_write_paths_blocked(sim_port, connect, name, call):
    port = sim_port()
    dev = connect(port)
    dev.start_stub()
    before = list(port.received_ops)
    with pytest.raises(ReadOnlyViolation):
        call(dev.loader)
    assert port.flash_writes == 0
    new_ops = port.received_ops[len(before):]
    assert not set(new_ops) & {0x02, 0x03, 0x04, 0x10, 0x11, 0x12, 0xD0, 0xD1, 0xD3}


def test_esptool_commands_write_flash_and_erase_blocked(sim_port, connect, tmp_path):
    from esptool import cmds

    port = sim_port()
    dev = connect(port)
    dev.start_stub()
    img = tmp_path / "x.bin"
    img.write_bytes(b"\xff" * 4096)
    with pytest.raises(ReadOnlyViolation):
        cmds.erase_flash(dev.loader, force=True)
    with pytest.raises(ReadOnlyViolation):
        cmds.write_flash(dev.loader, [(0, str(img))], force=True)
    assert port.flash_writes == 0


def test_espefuse_burn_blocked(sim_port, connect):
    from espefuse.efuse.esp32s31.fields import EspEfuses

    port = sim_port()
    dev = connect(port)
    ef = EspEfuses(dev.loader, skip_connect=False, do_not_confirm=True)
    ef["WR_DIS"].save(1)
    with pytest.raises(ReadOnlyViolation):
        ef.burn_all(check_batch_mode=False)
    assert port.flash_writes == 0


def test_efuse_read_path_performs_no_register_write(sim_port, connect):
    port = sim_port()
    dev = connect(port)
    safety.reset_state()
    result = dev.efuses()
    assert result["fields"]
    assert safety.STATE.allowed.get("WRITE_REG", 0) == 0


def test_locked_efuse_object_refuses_burn(sim_port, connect):
    from espefuse.efuse.esp32s31.fields import EspEfuses

    from metalio_probe.device import _lock_efuse_object

    dev = connect(sim_port())
    ef = EspEfuses(dev.loader, skip_connect=False)
    _lock_efuse_object(ef)
    with pytest.raises(ReadOnlyViolation):
        ef.burn_all()
    with pytest.raises(ReadOnlyViolation):
        ef.write_reg(0x20715000, 1)


def test_guard_installed_on_all_loader_classes():
    from esptool.loader import ESPLoader
    from esptool.targets import CHIP_DEFS

    assert getattr(ESPLoader.write, "_metalio_guard", False)
    for cls in CHIP_DEFS.values():
        assert cls.write is ESPLoader.write
        if cls.STUB_CLASS:
            assert cls.STUB_CLASS.write is ESPLoader.write


def test_network_guard_blocks_connections():
    code = (
        "import socket, sys; sys.path.insert(0, sys.argv[1]);"
        "from metalio_probe import safety; safety.install_network_guard();\n"
        "try:\n socket.create_connection(('127.0.0.1', 9)); print('FAIL')\n"
        "except safety.NetworkBlocked: print('OK')\n"
        "s = socket.socket()\n"
        "try:\n s.connect(('example.com', 443)); print('FAIL')\n"
        "except safety.NetworkBlocked: print('OK')\n"
    )
    from conftest import ROOT

    out = subprocess.run([sys.executable, "-c", code, str(ROOT)], capture_output=True, text=True, check=True).stdout
    assert out.split() == ["OK", "OK"]


def test_network_ports_refused():
    for p in ("rfc2217://host:4000", "socket://1.2.3.4:5"):
        with pytest.raises(ports.PortError):
            ports.validate_port(p)
    assert ports.validate_port("/dev/cu.usbmodem1101")


class _Raw:
    def __init__(self):
        self.written = []

    def write(self, b):
        self.written.append(b)

    def read(self, n):
        return b""

    in_waiting = 0

    def close(self):
        pass


def test_console_only_sends_panel_get():
    raw = _Raw()
    ser = console.ReadOnlySerial(raw)
    with pytest.raises(console.ConsoleError):
        ser.write(b'@VCOM {"id":1,"cmd":"panel.set","panel_id":"X","vcom_mv":-1500}\r\n')
    ser.send_vcom_get(7)
    assert raw.written == [b'@VCOM {"id":7,"cmd":"panel.get"}\r\n']
    assert not hasattr(console, "vcom_set_frame")
    assert console._FRAME_RE.match(b'@VCOM {"id":7,"cmd":"panel.set"}\r\n') is None
