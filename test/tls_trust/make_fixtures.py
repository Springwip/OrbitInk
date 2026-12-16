#!/usr/bin/env python3
"""Regenerates the TlsTrust test certificates and the ESP-IDF-format root bundle.

Test-only keys and certificates, never used anywhere else. Run from any directory:
    python3 test/tls_trust/make_fixtures.py
The bundle has the layout of ESP-IDF's x509_crt_bundle (as linked in the firmware): a table
of little-endian uint32 offsets (count = first offset / 4), then per root a little-endian
uint16 name length, a uint16 key length, the subject Name in DER and the
SubjectPublicKeyInfo in DER, sorted by name bytes.
"""
import datetime
import struct
from pathlib import Path

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, rsa
from cryptography.x509.oid import NameOID

OUT = Path(__file__).resolve().parent / 'fixtures'
LONG = (datetime.datetime(2025, 1, 1), datetime.datetime(2125, 1, 1))
PAST = (datetime.datetime(2000, 1, 1), datetime.datetime(2001, 1, 1))


def name(cn):
    return x509.Name([x509.NameAttribute(NameOID.ORGANIZATION_NAME, 'OrbitInk test'),
                      x509.NameAttribute(NameOID.COMMON_NAME, cn)])


def cert(subject, key, issuer, issuer_key, ca, dates=LONG, host=None):
    b = (x509.CertificateBuilder().subject_name(name(subject)).issuer_name(name(issuer))
         .public_key(key.public_key()).serial_number(x509.random_serial_number())
         .not_valid_before(dates[0]).not_valid_after(dates[1])
         .add_extension(x509.BasicConstraints(ca=ca, path_length=None), critical=True))
    if host:
        b = b.add_extension(x509.SubjectAlternativeName([x509.DNSName(host)]), critical=False)
    return b.sign(issuer_key, hashes.SHA256())


def save(stem, c, key=None):
    (OUT / f'{stem}.der').write_bytes(c.public_bytes(serialization.Encoding.DER))
    if key is not None:
        (OUT / f'{stem}.key.der').write_bytes(key.private_bytes(
            serialization.Encoding.DER, serialization.PrivateFormat.TraditionalOpenSSL,
            serialization.NoEncryption()))


def main():
    OUT.mkdir(exist_ok=True)
    rsa_root_key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
    ecc_root_key = ec.generate_private_key(ec.SECP256R1())
    stray_root_key = ec.generate_private_key(ec.SECP256R1())
    inter_key = ec.generate_private_key(ec.SECP256R1())
    old_inter_key = ec.generate_private_key(ec.SECP256R1())
    leaf_key = ec.generate_private_key(ec.SECP256R1())

    rsa_root = cert('Test RSA Root', rsa_root_key, 'Test RSA Root', rsa_root_key, True)
    ecc_root = cert('Test ECC Root', ecc_root_key, 'Test ECC Root', ecc_root_key, True)
    stray_root = cert('Stray Root', stray_root_key, 'Stray Root', stray_root_key, True)
    inter = cert('Test Intermediate', inter_key, 'Test RSA Root', rsa_root_key, True)
    old_inter = cert('Old Intermediate', old_inter_key, 'Test RSA Root', rsa_root_key, True, PAST)
    save('rsa_root', rsa_root)
    save('ecc_root', ecc_root)
    save('stray_root', stray_root)
    save('intermediate', inter)
    save('old_intermediate', old_inter)
    save('leaf_via_intermediate', cert('books.test', leaf_key, 'Test Intermediate', inter_key, False,
                                       host='books.test'), leaf_key)
    save('leaf_from_ecc_root', cert('ecc.test', leaf_key, 'Test ECC Root', ecc_root_key, False,
                                    host='ecc.test'), leaf_key)
    save('leaf_expired', cert('books.test', leaf_key, 'Test Intermediate', inter_key, False, PAST,
                              host='books.test'), leaf_key)
    save('leaf_from_stray_root', cert('books.test', leaf_key, 'Stray Root', stray_root_key, False,
                                      host='books.test'), leaf_key)
    # A server certificate (not a CA) used as an issuer: must never be accepted.
    save('signed_by_leaf', cert('evil.test', stray_root_key, 'books.test', leaf_key, False, host='evil.test'),
         stray_root_key)
    # Same subject, key and issuer name as the real intermediate, signed by a key that is not
    # the root's: only the signature check can tell it apart.
    save('forged_intermediate', cert('Test Intermediate', inter_key, 'Test RSA Root', stray_root_key, True))
    save('leaf_via_old_intermediate', cert('books.test', leaf_key, 'Old Intermediate', old_inter_key,
                                           False, host='books.test'), leaf_key)
    # The stray root is NOT in the bundle; it is only used as an SD card root in a test.
    rows = sorted(((c.subject.public_bytes(), c.public_key().public_bytes(
        serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo))
        for c in (rsa_root, ecc_root)), key=lambda r: r[0])
    table = 4 * len(rows)
    body = b''
    offsets = []
    for subject, spki in rows:
        offsets.append(table + len(body))
        body += struct.pack('<HH', len(subject), len(spki)) + subject + spki
    (OUT / 'bundle.bin').write_bytes(b''.join(struct.pack('<I', o) for o in offsets) + body)


if __name__ == '__main__':
    main()
