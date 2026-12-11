"""Écoute du port série du firmware constructeur.

Deux usages, tous deux facultatifs et proposés **après** les deux extractions :

* capture passive du journal de démarrage ;
* une seule requête de lecture au service VCOM du firmware constructeur :
  ``@VCOM {"id":N,"cmd":"panel.get"}`` (voir tools/vcom/README.md du fabricant).
  La commande d'écriture du service n'existe pas dans cet outil : la seule
  trame qu'il sait émettre est construite par ``vcom_get_frame`` et vérifiée par
  ``ReadOnlySerial``.
"""

from __future__ import annotations

import json
import re
import time

VCOM_PREFIX = "@VCOM "
_FRAME_RE = re.compile(rb'^@VCOM \{"id":([1-9][0-9]{0,9}),"cmd":"panel\.get"\}\r\n$')


class ConsoleError(RuntimeError):
    pass


def vcom_get_frame(request_id: int) -> bytes:
    if not 1 <= request_id <= 2147483647:
        raise ValueError("identifiant hors plage")
    return (VCOM_PREFIX + json.dumps({"id": request_id, "cmd": "panel.get"}, separators=(",", ":")) + "\r\n").encode()


class ReadOnlySerial:
    """Enveloppe d'un port série qui n'accepte d'émettre que la requête ``panel.get``."""

    def __init__(self, raw):
        self._raw = raw
        self.sent: list[bytes] = []

    def read_available(self) -> bytes:
        n = getattr(self._raw, "in_waiting", 0) or 1
        return self._raw.read(n) or b""

    def send_vcom_get(self, request_id: int) -> None:
        frame = vcom_get_frame(request_id)
        if not _FRAME_RE.match(frame):  # garde redondante, indépendante du constructeur
            raise ConsoleError("trame refusée")
        self._raw.write(frame)
        self.sent.append(frame)

    def write(self, *_a, **_k):
        raise ConsoleError("Écriture brute interdite sur le port du firmware constructeur.")

    def close(self) -> None:
        self._raw.close()


def open_passive(port: str, opener=None):
    """Ouvre le port sans activer DTR/RTS, pour ne pas redémarrer la puce."""
    if opener is not None:
        return ReadOnlySerial(opener(port))
    import serial

    s = serial.Serial()
    s.port = port
    s.baudrate = 115200
    s.timeout = 0.2
    s.dtr = False
    s.rts = False
    s.open()
    return ReadOnlySerial(s)


def capture(ser: ReadOnlySerial, seconds: float, on_text=None, clock=time.monotonic, sleep=time.sleep) -> str:
    buf = bytearray()
    end = clock() + seconds
    while clock() < end:
        chunk = ser.read_available()
        if chunk:
            buf += chunk
            if on_text:
                on_text(chunk.decode("utf-8", "replace"))
        else:
            sleep(0.05)
    return buf.decode("utf-8", "replace")


def query_vcom(ser: ReadOnlySerial, timeout: float = 6.0, request_id: int = 4701, clock=time.monotonic,
               sleep=time.sleep) -> tuple[dict | None, str]:
    """Envoie une requête panel.get et attend la réponse correspondante."""
    ser.send_vcom_get(request_id)
    text = ""
    end = clock() + timeout
    while clock() < end:
        chunk = ser.read_available()
        if not chunk:
            sleep(0.05)
            continue
        text += chunk.decode("utf-8", "replace")
        for line in text.splitlines():
            if line.startswith(VCOM_PREFIX):
                try:
                    data = json.loads(line[len(VCOM_PREFIX):])
                except json.JSONDecodeError:
                    continue
                if data.get("id") == request_id:
                    return data, text
    return None, text
