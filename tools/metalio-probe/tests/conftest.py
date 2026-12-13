import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

from metalio_probe import device, safety, simulation  # noqa: E402

MB = 1024 * 1024


@pytest.fixture(autouse=True)
def _guard():
    safety.install_esptool_guard()
    safety.reset_state()
    yield


def small_flash(size=1 * MB):
    import hashlib

    seed = hashlib.sha256(b"metalio").digest()
    return (seed * (size // 32))[:size]


@pytest.fixture
def sim_port():
    def make(**kw):
        kw.setdefault("flash", small_flash())
        kw.setdefault("jedec", 0x1440C8)  # 1 Mo
        return simulation.FakeS31Port(**kw)

    return make


@pytest.fixture
def connect():
    def do(port):
        return device.ReadOnlyDevice.connect(port, connect_mode="no-reset", attempts=1)

    return do
