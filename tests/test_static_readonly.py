"""Garantie par conception : le code de l'outil n'appelle aucune fonction d'écriture."""

import ast
from pathlib import Path

PKG = Path(__file__).resolve().parent.parent / "metalio_probe"

FORBIDDEN_CALLS = {
    "write_flash", "erase_flash", "erase_region", "flash_begin", "flash_block", "flash_finish",
    "flash_defl_begin", "flash_defl_block", "flash_defl_finish", "flash_encrypt_block", "write_mem",
    "write_status", "write_flash_status", "burn", "burn_all", "burn_efuse", "burn_key", "burn_bit",
    "burn_block_data", "burn_key_digest", "burn_custom_mac", "write_efuses", "efuse_program",
    "read_protect_efuse", "write_protect_efuse", "set_flash_voltage", "load_ram", "run",
    "soft_reset", "write_nand_spare", "merge_bin", "elf2image", "mem_block", "mem_begin", "mem_finish",
    "Popen", "check_call", "check_output", "call", "spawn", "execv", "execvp",
}
FORBIDDEN_MODULES = {"subprocess", "pty", "requests", "urllib", "http", "socketserver", "ftplib", "smtplib"}
FORBIDDEN_TEXT = ["write-flash", "erase-flash", "erase-region", "burn-efuse", "burn-key", "panel.set", "AT+WDATA"]


def sources():
    return sorted(PKG.rglob("*.py"))


def test_no_forbidden_calls():
    offenders = []
    for path in sources():
        tree = ast.parse(path.read_text(encoding="utf-8"))
        for node in ast.walk(tree):
            if isinstance(node, ast.Call):
                f = node.func
                name = f.attr if isinstance(f, ast.Attribute) else (f.id if isinstance(f, ast.Name) else None)
                is_os = isinstance(f, ast.Attribute) and isinstance(f.value, ast.Name) and f.value.id == "os"
                if name in FORBIDDEN_CALLS or (is_os and name in {"system", "popen", "execv", "fork", "remove", "unlink"}):
                    offenders.append(f"{path.name}:{node.lineno} {name}()")
    assert not offenders, offenders


def test_no_process_or_network_modules():
    offenders = []
    for path in sources():
        tree = ast.parse(path.read_text(encoding="utf-8"))
        for node in ast.walk(tree):
            mods = []
            if isinstance(node, ast.Import):
                mods = [a.name.split(".")[0] for a in node.names]
            elif isinstance(node, ast.ImportFrom) and node.module and node.level == 0:
                mods = [node.module.split(".")[0]]
            offenders += [f"{path.name}:{node.lineno} {m}" for m in mods if m in FORBIDDEN_MODULES]
    assert not offenders, offenders


def test_no_write_command_strings_in_code():
    offenders = []
    for path in sources():
        text = path.read_text(encoding="utf-8")
        for word in FORBIDDEN_TEXT:
            if word in text and path.name != "test_static_readonly.py":
                offenders.append(f"{path.name}: {word}")
    assert not offenders, offenders


def test_restore_is_documentation_only():
    tree = ast.parse((PKG / "restore.py").read_text(encoding="utf-8"))
    imported = {a.name for n in ast.walk(tree) if isinstance(n, ast.Import) for a in n.names}
    imported |= {n.module for n in ast.walk(tree) if isinstance(n, ast.ImportFrom) and n.module}
    assert not {m for m in imported if m.split(".")[0] in {"esptool", "espefuse", "serial", "subprocess"}}
    tmpl = (PKG / "templates" / "restauration.md").read_text(encoding="utf-8")
    assert "n'exécute jamais cette procédure" in tmpl


def test_device_class_exposes_only_reads():
    from metalio_probe.device import ReadOnlyDevice

    public = {n for n in dir(ReadOnlyDevice) if not n.startswith("_")}
    assert public <= {
        "connect", "loader", "is_stub", "secure_download_mode", "start_stub", "attach_flash", "chip_info",
        "security_info", "flash_info", "read_flash", "flash_md5", "efuses", "reboot_to_firmware", "close",
    }
