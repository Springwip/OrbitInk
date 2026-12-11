"""Parcours complet de l'assistant, rapports et expurgation."""

import json
import re
from types import SimpleNamespace

import pytest

from metalio_probe import cli, simulation
from metalio_probe.device import ReadOnlyDevice

SECRETS = ["secret-simule", "ReseauSimule", "00:11:22:33:44:55", "44444444", "SN-TEST-123"]


def args(tmp_path, **kw):
    base = dict(port="sim", sortie=str(tmp_path / "out"), oui=True, tentatives=1, duree_journal=0,
                sans_journal=False, simulation=False, analyser=None)
    base.update(kw)
    return SimpleNamespace(**base)


def run(tmp_path, port, answers=None, **kw):
    ui = cli.UI(assume_yes=True, answers=answers or {})

    def connector(_p, connect_mode="no-reset", attempts=1):
        return ReadOnlyDevice.connect(port, connect_mode="no-reset", attempts=1)

    code = cli.run_wizard(args(tmp_path, **kw), ui, connector=connector,
                          opener=lambda _p: simulation.FakeFirmwareSerial())
    out = next((tmp_path / "out").glob("metalio-4plus-*"))
    return code, out


@pytest.fixture(scope="module")
def full_run(tmp_path_factory):
    tmp = tmp_path_factory.mktemp("e2e")
    from metalio_probe import safety

    safety.install_esptool_guard()
    safety.reset_state()
    port = simulation.FakeS31Port()
    code, out = run(tmp, port, answers={"obs.serial": "SN-TEST-123", "hwrev.observed": "1.4"})
    return code, out, port


def test_full_run_produces_all_deliverables(full_run):
    code, out, port = full_run
    assert code == 0
    for rel in ["brut/flash-complete-1.bin", "brut/flash-complete-2.bin", "brut/SHA256SUMS", "brut/efuses.json",
                "brut/nvs-complet.json", "brut/journal-demarrage.log", "brut/table-partitions.bin", "brut/vcom.json",
                "rapports/rapport.md", "rapports/rapport.json", "rapports/partitions.csv",
                "partage/rapport-expurge.md", "partage/rapport-expurge.json",
                "restauration/PROCEDURE-RESTAURATION.md", "LISEZMOI.txt"]:
        assert (out / rel).is_file(), rel
    assert port.flash_writes == 0


def test_report_content(full_run):
    _, out, _ = full_run
    rep = json.loads((out / "rapports/rapport.json").read_text())
    sources = {f["source"] for f in rep["faits"]}
    assert sources == {"extrait", "déduit", "documentation", "observation manuelle"}
    assert rep["sauvegardes"]["verification"]["extractions_identiques"] is True
    assert rep["sauvegardes"]["verification"]["md5_puce_concorde"] is True
    assert rep["non_accessibles"] and rep["recommandations"]
    assert rep["garde_lecture_seule"]["operations_refusees"] == []
    ops = rep["garde_lecture_seule"]["operations_autorisees"]
    assert not set(ops) & {"FLASH_BEGIN", "FLASH_DATA", "ERASE_FLASH", "ERASE_REGION", "FLASH_DEFL_BEGIN"}
    facts = {f["key"]: f for f in rep["faits"]}
    assert facts["vcom.mv"]["value"] == -1380 and facts["vcom.mv"]["source"] == "extrait"
    assert facts["doc.panel"]["source"] == "documentation"
    assert facts["hwrev.observed"]["source"] == "observation manuelle"
    assert "pas de réponse" not in json.dumps(rep["non_accessibles"])


def test_shared_report_is_redacted(full_run):
    _, out, _ = full_run
    for f in (out / "partage").iterdir():
        text = f.read_text()
        for s in SECRETS:
            assert s not in text, (f.name, s)
        assert not re.search(r"\b([0-9A-F]{2}:){5}[0-9A-F]{2}\b", text)
    md = (out / "partage/rapport-expurge.md").read_text()
    assert "E0470A14-AF_SIMULATION" in md and "-1380" in md


def test_full_report_masks_wifi_password_but_raw_keeps_it(full_run):
    _, out, _ = full_run
    assert "secret-simule" not in (out / "rapports/rapport.json").read_text()
    assert "secret-simule" in (out / "brut/nvs-complet.json").read_text()


def test_checksums_cover_raw_files(full_run):
    import hashlib

    _, out, _ = full_run
    for line in (out / "brut/SHA256SUMS").read_text().splitlines():
        h, name = line.split("  ")
        assert hashlib.sha256((out / "brut" / name).read_bytes()).hexdigest() == h


def test_restore_procedure_mentions_dump_and_is_manual(full_run):
    _, out, _ = full_run
    proc = (out / "restauration/PROCEDURE-RESTAURATION.md").read_text()
    rep = json.loads((out / "rapports/rapport.json").read_text())
    sha = rep["sauvegardes"]["extractions"][0]["sha256"]
    assert sha in proc and "n'exécute jamais" in proc


def test_disconnection_still_writes_report(tmp_path, sim_port):
    port = sim_port(fail_read_at=1)
    code, out = run(tmp_path, port, sans_journal=True)
    assert code == 5
    rep = json.loads((out / "rapports/rapport.json").read_text())
    assert any("interrompue" in e or "erreur à" in e for e in rep["erreurs"])
    assert not (out / "restauration/PROCEDURE-RESTAURATION.md").exists()
    assert list((out / "brut").glob("*.incomplet"))


def test_secure_download_mode_explained(tmp_path, sim_port):
    code, out = run(tmp_path, sim_port(secure_download=True), sans_journal=True)
    rep = json.loads((out / "rapports/rapport.json").read_text())
    assert code == 0
    assert any("sécurisé" in u["reason"] for u in rep["non_accessibles"])
    assert not list((out / "brut").glob("flash-complete-*.bin"))
    assert any("restreint" in r for r in rep["recommandations"])


def test_mismatching_dumps_flagged(tmp_path, sim_port):
    code, out = run(tmp_path, sim_port(corrupt_second_read=True), sans_journal=True)
    rep = json.loads((out / "rapports/rapport.json").read_text())
    assert rep["sauvegardes"]["verification"]["extractions_identiques"] is False
    assert any("NON fiable" in e for e in rep["erreurs"])
    assert any("ne rien installer" in r for r in rep["recommandations"])


def test_output_inside_git_repo_refused(tmp_path):
    (tmp_path / "repo" / ".git").mkdir(parents=True)
    with pytest.raises(SystemExit):
        cli.check_output_dir(tmp_path / "repo" / "sortie")
    with pytest.raises(SystemExit):
        cli.check_output_dir(cli.TOOL_DIR / "sortie")


def test_offline_analysis(tmp_path):
    img = tmp_path / "dump.bin"
    img.write_bytes(simulation.synthetic_flash())
    code = cli.run_offline(SimpleNamespace(analyser=str(img), sortie=str(tmp_path / "re")), cli.UI(assume_yes=True))
    assert code == 0
    out = next((tmp_path / "re").glob("metalio-4plus-*"))
    rep = json.loads((out / "rapports/rapport.json").read_text())
    assert rep["mode"] == "analyse hors ligne"
