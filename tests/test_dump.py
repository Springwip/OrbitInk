"""Double extraction, empreintes, interruptions."""

import hashlib
import shutil
import subprocess

import pytest

from conftest import small_flash
from metalio_probe import dump
from metalio_probe.device import ExtractionInterrupted


def _ready(connect, port):
    dev = connect(port)
    dev.start_stub()
    dev.attach_flash()
    return dev


def test_two_identical_dumps_and_chip_md5(sim_port, connect, tmp_path):
    flash = small_flash()
    dev = _ready(connect, sim_port(flash=flash))
    a = dump.dump_once(dev, len(flash), tmp_path / "a.bin")
    b = dump.dump_once(dev, len(flash), tmp_path / "b.bin")
    v = dump.verify(a, b, dev.flash_md5(0, len(flash)))
    assert a.sha256 == hashlib.sha256(flash).hexdigest()
    assert v.identical and v.chip_md5_ok
    assert (tmp_path / "a.bin").read_bytes() == flash
    assert not list(tmp_path.glob("*.partiel"))


def test_mismatch_detected(sim_port, connect, tmp_path):
    flash = small_flash()
    dev = _ready(connect, sim_port(flash=flash, corrupt_second_read=True))
    a = dump.dump_once(dev, len(flash), tmp_path / "a.bin")
    b = dump.dump_once(dev, len(flash), tmp_path / "b.bin")
    v = dump.verify(a, b, dev.flash_md5(0, len(flash)))
    assert not v.identical
    assert v.differing_sectors == ["0x00000000"]
    assert v.chip_md5_ok is False


def test_disconnection_leaves_incomplete_file(sim_port, connect, tmp_path):
    flash = small_flash()
    dev = _ready(connect, sim_port(flash=flash, fail_read_at=2))
    with pytest.raises(ExtractionInterrupted) as e:
        dump.dump_once(dev, len(flash), tmp_path / "a.bin", chunk=0x10000)
    assert "0x20000" in str(e.value)
    assert not (tmp_path / "a.bin").exists()
    assert (tmp_path / "a.bin.incomplet").exists()


def test_user_interrupt(sim_port, connect, tmp_path):
    flash = small_flash()
    dev = _ready(connect, sim_port(flash=flash))

    def progress(done, total):
        if done >= total // 2:
            raise KeyboardInterrupt

    with pytest.raises(ExtractionInterrupted) as e:
        dump.dump_once(dev, len(flash), tmp_path / "a.bin", progress, chunk=0x40000)
    assert "utilisateur" in str(e.value)
    assert not (tmp_path / "a.bin").exists()


def test_checksum_file_is_shasum_compatible(tmp_path):
    (tmp_path / "x.bin").write_bytes(b"abc")
    dump.write_checksums(tmp_path / "SHA256SUMS", {"x.bin": hashlib.sha256(b"abc").hexdigest()})
    tool = shutil.which("shasum") or shutil.which("sha256sum")
    if not tool:
        pytest.skip("aucun outil shasum")
    cmd = [tool, "-a", "256", "-c", "SHA256SUMS"] if tool.endswith("shasum") else [tool, "-c", "SHA256SUMS"]
    assert subprocess.run(cmd, cwd=tmp_path, capture_output=True).returncode == 0
    (tmp_path / "x.bin").write_bytes(b"abd")
    assert subprocess.run(cmd, cwd=tmp_path, capture_output=True).returncode != 0
