"""HTTPS: the reader syncs with a server whose certificate it trusts, and refuses one it
cannot trust without sending it anything, keeping its own position for the next sync.

The simulator's HTTP client is curl, which checks certificates the way the device does
(the issuer must be trusted, the name must match); CURL_CA_BUNDLE stands in for the
firmware's root list. The device's own wolfSSL path is covered by the native
TlsTrustDeviceTest, which runs the firmware's exact wolfSSL build."""

from __future__ import annotations

import contextlib
import socket
import ssl
import subprocess
import tempfile
import threading
import urllib.parse
from pathlib import Path

from formats import read_progress_bin
from kosync import BASE_URL
from scenarios.catalog import BATCH_END, DOWNLOAD_MISSING
from server import load_seed, peer_device, server_listing_copies
from sim import POWER_PRESS, SIM_DEVICE_ID, run_simulator, sd_card


def _openssl(*args: str) -> None:
    subprocess.run(["openssl", *args], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def _make_ca(folder: Path, name: str) -> tuple[Path, Path]:
    key, cert = folder / f"{name}.key", folder / f"{name}.pem"
    _openssl("req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes",
             "-keyout", str(key), "-out", str(cert), "-days", "2", "-subj", f"/CN=OrbitInk test {name}",
             "-addext", "basicConstraints=critical,CA:TRUE",
             "-addext", "keyUsage=critical,keyCertSign,cRLSign")
    return cert, key


def _make_leaf(folder: Path, name: str, ca: tuple[Path, Path], san: str) -> tuple[Path, Path]:
    key, csr, cert = folder / f"{name}.key", folder / f"{name}.csr", folder / f"{name}.pem"
    ext = folder / f"{name}.ext"
    ext.write_text("basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\n"
                   f"extendedKeyUsage=serverAuth\nsubjectAltName={san}\n")
    _openssl("req", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes",
             "-keyout", str(key), "-out", str(csr), "-subj", f"/CN={name}")
    _openssl("x509", "-req", "-in", str(csr), "-CA", str(ca[0]), "-CAkey", str(ca[1]), "-CAcreateserial",
             "-out", str(cert), "-days", "2", "-sha256", "-extfile", str(ext))
    return cert, key


class TlsFront:
    """A TLS front for the test server on one fixed local port, whose certificate can be
    swapped between runs so the reader keeps one server URL. It counts the connections
    that carried a request and forwards their bytes to the plain test server."""

    def __init__(self, folder: Path, server_url: str) -> None:
        trusted_ca = _make_ca(folder, "trusted-ca")
        stranger_ca = _make_ca(folder, "stranger-ca")
        self.trusted_roots = trusted_ca[0]
        self.certificates = {
            "trusted": _make_leaf(folder, "trusted", trusted_ca, "DNS:localhost,IP:127.0.0.1"),
            "other_host": _make_leaf(folder, "other-host", trusted_ca, "DNS:bookorbit.invalid"),
            "unknown_authority": _make_leaf(folder, "unknown-authority", stranger_ca,
                                            "DNS:localhost,IP:127.0.0.1"),
        }
        upstream = urllib.parse.urlsplit(server_url)
        self.upstream = (upstream.hostname or "127.0.0.1", upstream.port or 80)
        self.listener = socket.create_server(("127.0.0.1", 0))
        self.url = f"https://localhost:{self.listener.getsockname()[1]}"
        self.forwarded = 0
        self.context: ssl.SSLContext | None = None
        self.use("trusted")
        self.thread = threading.Thread(target=self._serve, daemon=True)
        self.thread.start()

    def use(self, kind: str) -> None:
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(*map(str, self.certificates[kind]))
        self.context = context
        self.forwarded = 0

    def close(self) -> None:
        self.listener.close()

    def _serve(self) -> None:
        while True:
            try:
                client, _ = self.listener.accept()
            except OSError:
                return
            threading.Thread(target=self._handle, args=(client,), daemon=True).start()

    def _handle(self, client: socket.socket) -> None:
        try:
            secure = self.context.wrap_socket(client, server_side=True)
        except (ssl.SSLError, OSError):
            client.close()  # the reader refused the certificate: nothing reaches the server
            return
        try:
            first = secure.recv(65536)
        except (ssl.SSLError, OSError):
            first = b""
        if not first:
            secure.close()  # handshake done, then dropped: the client checked the name afterwards
            return
        self.forwarded += 1  # a request was sent through this certificate
        upstream = socket.create_connection(self.upstream)
        upstream.sendall(first)

        def pipe(source, sink) -> None:
            try:
                while data := source.recv(65536):
                    sink.sendall(data)
            except OSError:
                pass
            finally:
                for end in (source, sink):
                    with contextlib.suppress(OSError):
                        end.shutdown(socket.SHUT_RDWR)

        back = threading.Thread(target=pipe, args=(upstream, secure), daemon=True)
        back.start()
        pipe(secure, upstream)
        back.join(timeout=60)
        secure.close()
        upstream.close()


@contextlib.contextmanager
def tls_front(server_url: str = BASE_URL):
    with tempfile.TemporaryDirectory(prefix="orbitink-tls-") as tmp:
        front = TlsFront(Path(tmp), server_url)
        try:
            yield front
        finally:
            front.close()


# A refused sync stays on its failure screen until Back; the sync runs after a restart.
BACK_AFTER_FAILURE = "8000:BACK"


def _sync_through(fs, front: TlsFront, what: str, refused: bool, trust_test_root: bool = True) -> str:
    env = {"CURL_CA_BUNDLE": str(front.trusted_roots)} if trust_test_root else {}
    output = run_simulator(fs, POWER_PRESS, choice="upload", timeout_s=90, extra_env=env,
                           after_reboot_script=BACK_AFTER_FAILURE if refused else None)
    assert "sync scenario finished" in output, f"{what} never reached its end marker"
    return output


def scenario_tls_refused_certificate_keeps_progress() -> None:
    """A certificate for another address, then one from an unknown authority: each sync
    is refused before any request reaches the server (no credentials, no position), the
    server keeps its position, the reader keeps its own and records no sync. The same
    card then syncs through a trusted certificate and uploads that position."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][1]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])

    with tls_front() as front, sd_card(manifest) as fs:
        fs.update_bookorbit(serverUrl=front.url)
        sim_path = fs.open_book(seeded, progress=(3, 0, 1))
        local_before = read_progress_bin(fs.progress_file(sim_path))

        for kind in ("other_host", "unknown_authority"):
            front.use(kind)
            _sync_through(fs, front, f"sync with the {kind} certificate", refused=True)
            assert front.forwarded == 0, f"{kind}: {front.forwarded} connection(s) reached the server"
            remote = peer.get_progress(book_hash)
            assert remote.get("device_id") != SIM_DEVICE_ID, f"{kind}: the server took a position: {remote}"
            assert read_progress_bin(fs.progress_file(sim_path)) == local_before, f"{kind}: local position changed"
            assert fs.read_sync_marker(book_hash) is None, f"{kind}: a refused sync was recorded as done"

        front.use("trusted")
        _sync_through(fs, front, "sync with the trusted certificate", refused=False)
        assert front.forwarded > 0, "the trusted certificate was refused"

    remote = peer.get_progress(book_hash)
    assert float(remote.get("percentage", 0)) > 0.5, f"server progress not advanced: {remote}"
    assert remote.get("device_id") == SIM_DEVICE_ID, f"unexpected device id: {remote}"


def scenario_tls_trusted_certificate_without_extra_root_is_refused() -> None:
    """Without the test authority in the trusted roots (CURL_CA_BUNDLE unset: the system
    list), the same trusted-looking certificate is refused: trust comes from the root
    list, not from the certificate itself."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][1]
    with tls_front() as front, sd_card(manifest) as fs:
        fs.update_bookorbit(serverUrl=front.url)
        fs.open_book(seeded, progress=(3, 0, 1))
        _sync_through(fs, front, "sync without the test root", refused=True, trust_test_root=False)
        assert front.forwarded == 0, f"{front.forwarded} connection(s) reached the server"


def scenario_tls_book_downloads_share_connections() -> None:
    """A run of Download missing books fetches each book's file on the connection its details came
    on, and goes on to the next book with it: opening one costs a reader more than 2 s, and each
    book used to open two. Ten books are twenty requests, at most eight to a connection."""
    manifest, _ = load_seed()
    count = 10
    with server_listing_copies(count) as (url, _), tls_front(url) as front, sd_card(manifest) as fs:
        fs.update_bookorbit(serverUrl=front.url)
        roots = str(front.trusted_roots)
        output = run_simulator(fs, input_script=";".join([*DOWNLOAD_MISSING, "40000:QUIT"]), choice="apply",
                               timeout_s=90, extra_env={"CURL_CA_BUNDLE": roots, "ORBITINK_SIM_TRUSTED_ROOTS": roots})
        end = BATCH_END.search(output)
        assert end and end.groups() == (str(count), "0", ""), f"ended with {end}"
        assert len(list((fs.fs / "Copies").glob("*.epub"))) == count, "a book is missing from the card"
        # The catalog's own screens and listing pages open a few more than the three of the books.
        assert front.forwarded < count, f"{front.forwarded} connections for {count} books"
