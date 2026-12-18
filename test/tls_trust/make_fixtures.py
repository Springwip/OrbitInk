#!/usr/bin/env python3
"""Regenerates the TlsTrust test certificates and the ESP-IDF-format root bundle.

Test-only keys and certificates, never used anywhere else. Run from any directory:
    python3 test/tls_trust/make_fixtures.py          (all of them, new keys)
    python3 test/tls_trust/make_fixtures.py --p384   (only the P-384 chain)
The bundle has the layout of ESP-IDF's x509_crt_bundle (as linked in the firmware): a table
of little-endian uint32 offsets (count = first offset / 4), then per root a little-endian
uint16 name length, a uint16 key length, the subject Name in DER and the
SubjectPublicKeyInfo in DER, sorted by name bytes.
"""
import datetime
import ipaddress
import struct
from pathlib import Path

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, ed25519, rsa
from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID

OUT = Path(__file__).resolve().parent / 'fixtures'
LONG = (datetime.datetime(2025, 1, 1), datetime.datetime(2125, 1, 1))
PAST = (datetime.datetime(2000, 1, 1), datetime.datetime(2001, 1, 1))


def name(cn):
    return x509.Name([x509.NameAttribute(NameOID.ORGANIZATION_NAME, 'OrbitInk test'),
                      x509.NameAttribute(NameOID.COMMON_NAME, cn)])


def cert(subject, key, issuer, issuer_key, ca, dates=LONG, host=None, path_length=None, extensions=(),
         digest=hashes.SHA256):
    b = (x509.CertificateBuilder().subject_name(name(subject)).issuer_name(name(issuer))
         .public_key(key.public_key()).serial_number(x509.random_serial_number())
         .not_valid_before(dates[0]).not_valid_after(dates[1])
         .add_extension(x509.BasicConstraints(ca=ca, path_length=path_length), critical=True))
    if host:
        b = b.add_extension(x509.SubjectAlternativeName([x509.DNSName(host)]), critical=False)
    extensions = list(extensions)
    if ca and not any(isinstance(e, x509.KeyUsage) for e, _ in extensions):
        extensions.append(key_usage(True))  # wolfSSL, like RFC 5280, requires keyCertSign on a CA
    for extension, critical in extensions:
        b = b.add_extension(extension, critical=critical)
    return b.sign(issuer_key, digest())


def der(tag, body):
    n = len(body)
    length = bytes([n]) if n < 0x80 else bytes([0x81, n]) if n < 0x100 else bytes([0x82, n >> 8, n & 0xFF])
    return bytes([tag]) + length + body


def resign_sha1(c, issuer_key):
    """The ECDSA certificate `c` signed again by `issuer_key` with ecdsa-with-SHA1."""
    sha256 = der(0x30, der(0x06, bytes.fromhex('2a8648ce3d040302')))
    sha1 = der(0x30, der(0x06, bytes.fromhex('2a8648ce3d0401')))
    tbs = c.tbs_certificate_bytes
    assert tbs.count(sha256) == 1
    content = tbs[2 + (tbs[1] & 0x7F if tbs[1] & 0x80 else 0):].replace(sha256, sha1)
    tbs = der(0x30, content)
    signature = issuer_key.sign(tbs, ec.ECDSA(hashes.SHA1()))
    return der(0x30, tbs + sha1 + der(0x03, b'\x00' + signature))


def key_usage(cert_sign):
    return (x509.KeyUsage(digital_signature=not cert_sign, content_commitment=False, key_encipherment=False,
                          data_encipherment=False, key_agreement=False, key_cert_sign=cert_sign,
                          crl_sign=cert_sign, encipher_only=False, decipher_only=False), True)


def key_ids(subject_key, issuer_id):
    """Subject and authority key identifiers; issuer_id is the issuer's own identifier."""
    return [(x509.SubjectKeyIdentifier.from_public_key(subject_key.public_key()), False),
            (x509.AuthorityKeyIdentifier(issuer_id, None, None), False)]


def save(stem, c, key=None):
    (OUT / f'{stem}.der').write_bytes(c.public_bytes(serialization.Encoding.DER))
    if key is not None:
        (OUT / f'{stem}.key.der').write_bytes(key.private_bytes(
            serialization.Encoding.DER, serialization.PrivateFormat.TraditionalOpenSSL,
            serialization.NoEncryption()))


def p384_fixtures():
    """J3-3 (beta.4): a chain shaped like Let's Encrypt's ECDSA one, a P-384 root and
    intermediate signing with ecdsa-with-SHA384, over a P-256 server key. The root is not in
    the bundle: the tests hand it over as an SD card root. Regenerated alone with --p384."""
    OUT.mkdir(exist_ok=True)
    root_key = ec.generate_private_key(ec.SECP384R1())
    inter_key = ec.generate_private_key(ec.SECP384R1())
    other_key = ec.generate_private_key(ec.SECP384R1())
    leaf_key = ec.generate_private_key(ec.SECP256R1())
    save('p384_root', cert('Test P-384 Root', root_key, 'Test P-384 Root', root_key, True, digest=hashes.SHA384))
    save('p384_intermediate', cert('Test P-384 Intermediate', inter_key, 'Test P-384 Root', root_key, True,
                                   digest=hashes.SHA384))
    # Same names and key, signed by another P-384 key: only the P-384 signature check refuses it.
    save('p384_forged_intermediate', cert('Test P-384 Intermediate', inter_key, 'Test P-384 Root', other_key,
                                          True, digest=hashes.SHA384))
    save('leaf_via_p384', cert('p384.test', leaf_key, 'Test P-384 Intermediate', inter_key, False,
                               host='p384.test', digest=hashes.SHA384), leaf_key)


def main():
    OUT.mkdir(exist_ok=True)
    p384_fixtures()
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

    # TLS-1 (L2): wolfSSL's own checks, each against a chain that is otherwise valid.
    # An intermediate whose KeyUsage lacks keyCertSign.
    no_sign = cert('No CertSign Intermediate', inter_key, 'Test RSA Root', rsa_root_key, True,
                   extensions=[key_usage(False)])
    save('intermediate_no_certsign', no_sign)
    save('leaf_via_no_certsign', cert('books.test', leaf_key, 'No CertSign Intermediate', inter_key, False,
                                      host='books.test'), leaf_key)
    # Path length: an intermediate with pathLen 0 (or 1) above another intermediate.
    sub_key = ec.generate_private_key(ec.SECP256R1())
    for length in (0, 1):
        save(f'intermediate_pathlen{length}', cert(f'PathLen{length} Intermediate', inter_key, 'Test RSA Root',
                                                   rsa_root_key, True, path_length=length))
        save(f'sub_intermediate{length}', cert(f'Sub{length} Intermediate', sub_key,
                                               f'PathLen{length} Intermediate', inter_key, True))
        save(f'leaf_via_sub{length}', cert('books.test', leaf_key, f'Sub{length} Intermediate', sub_key, False,
                                           host='books.test'), leaf_key)
    # Extended key usage: client authentication only, then server authentication.
    for stem, usage in (('leaf_client_auth', ExtendedKeyUsageOID.CLIENT_AUTH),
                        ('leaf_server_auth', ExtendedKeyUsageOID.SERVER_AUTH)):
        save(stem, cert('books.test', leaf_key, 'Test Intermediate', inter_key, False, host='books.test',
                        extensions=[(x509.ExtendedKeyUsage([usage]), False)]), leaf_key)
    # A critical extension no implementation knows.
    unknown = x509.UnrecognizedExtension(x509.ObjectIdentifier('1.3.6.1.4.1.55555.1'), b'\x05\x00')
    save('leaf_unknown_critical', cert('books.test', leaf_key, 'Test Intermediate', inter_key, False,
                                       host='books.test', extensions=[(unknown, True)]), leaf_key)
    save('leaf_unknown_noncritical', cert('books.test', leaf_key, 'Test Intermediate', inter_key, False,
                                          host='books.test', extensions=[(unknown, False)]), leaf_key)
    # The same two checks on an intermediate: EKU code signing only, an unknown critical extension.
    save('intermediate_code_signing', cert('Code Signing Intermediate', inter_key, 'Test RSA Root', rsa_root_key,
                                           True, extensions=[(x509.ExtendedKeyUsage(
                                               [ExtendedKeyUsageOID.CODE_SIGNING]), False)]))
    save('leaf_via_code_signing', cert('books.test', leaf_key, 'Code Signing Intermediate', inter_key, False,
                                       host='books.test'), leaf_key)
    save('intermediate_any_usage', cert('Any Usage Intermediate', inter_key, 'Test RSA Root', rsa_root_key, True,
                                        extensions=[(x509.ExtendedKeyUsage(
                                            [ExtendedKeyUsageOID.ANY_EXTENDED_KEY_USAGE]), False)]))
    save('leaf_via_any_usage', cert('books.test', leaf_key, 'Any Usage Intermediate', inter_key, False,
                                    host='books.test'), leaf_key)
    save('intermediate_unknown_critical', cert('Critical Intermediate', inter_key, 'Test RSA Root',
                                               rsa_root_key, True, extensions=[(unknown, True)]))
    save('leaf_via_unknown_critical', cert('books.test', leaf_key, 'Critical Intermediate', inter_key, False,
                                           host='books.test'), leaf_key)
    # TLS-t: the real intermediate's name as issuer, signed by another key.
    save('forged_leaf', cert('books.test', leaf_key, 'Test Intermediate', stray_root_key, False,
                             host='books.test'), leaf_key)
    # TLS-2: a root from the SD card with an intermediate below it.
    save('stray_intermediate', cert('Stray Intermediate', inter_key, 'Stray Root', stray_root_key, True))
    save('leaf_via_stray_intermediate', cert('books.test', leaf_key, 'Stray Intermediate', inter_key, False,
                                             host='books.test'), leaf_key)
    # A server certificate signed with SHA-1 (DER, as the library refuses to make one).
    (OUT / 'leaf_sha1.der').write_bytes(resign_sha1(
        cert('books.test', leaf_key, 'Test Intermediate', inter_key, False, host='books.test'), inter_key))
    # An intermediate signed with SHA-1 by the ECC bundle root.
    (OUT / 'intermediate_sha1.der').write_bytes(resign_sha1(
        cert('Sha1 Intermediate', inter_key, 'Test ECC Root', ecc_root_key, True), ecc_root_key))
    save('leaf_via_sha1_intermediate', cert('books.test', leaf_key, 'Sha1 Intermediate', inter_key, False,
                                            host='books.test'), leaf_key)
    # A bundle root the server also sends, self-signed with SHA-1 as many old roots are.
    (OUT / 'ecc_root_sha1.der').write_bytes(resign_sha1(ecc_root, ecc_root_key))
    (OUT / 'leaf_sha1.key.der').write_bytes((OUT / 'leaf_via_intermediate.key.der').read_bytes())
    # Key identifiers: a bundle root whose subject key identifier is not derived from its key
    # (some public roots do this); its intermediate names it by that identifier.
    odd_root_key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
    odd_id = bytes(range(1, 21))
    odd_root = cert('Odd KeyId Root', odd_root_key, 'Odd KeyId Root', odd_root_key, True,
                    extensions=[(x509.SubjectKeyIdentifier(odd_id), False)])
    save('odd_root', odd_root)
    odd_inter = cert('Odd Intermediate', inter_key, 'Odd KeyId Root', odd_root_key, True,
                     extensions=key_ids(inter_key, odd_id))
    save('odd_intermediate', odd_inter)
    odd_inter_id = x509.SubjectKeyIdentifier.from_public_key(inter_key.public_key()).digest
    save('leaf_via_odd', cert('odd.test', leaf_key, 'Odd Intermediate', inter_key, False, host='odd.test',
                              extensions=key_ids(leaf_key, odd_inter_id)), leaf_key)
    # The same intermediate signed by another key: naming the root's key identifier is not enough.
    save('odd_intermediate_forged', cert('Odd Intermediate', inter_key, 'Odd KeyId Root', stray_root_key, True,
                                         extensions=key_ids(inter_key, odd_id)))
    # A bundle root also sent by the server, cross-signed by a root outside the bundle.
    save('rsa_root_cross_signed', cert('Test RSA Root', rsa_root_key, 'Stray Root', stray_root_key, True))
    # Certificates a user may copy to the SD card for a private server: a self-signed one
    # marked as a CA, and one that is not (a plain self-signed server certificate).
    self_key = ec.generate_private_key(ec.SECP256R1())
    both_usages = (x509.KeyUsage(digital_signature=True, content_commitment=False, key_encipherment=False,
                                 data_encipherment=False, key_agreement=False, key_cert_sign=True,
                                 crl_sign=False, encipher_only=False, decipher_only=False), True)
    save('selfsigned_ca', cert('books.test', self_key, 'books.test', self_key, True, host='books.test',
                               extensions=[both_usages]), self_key)
    plain_key = ec.generate_private_key(ec.SECP256R1())
    save('selfsigned_leaf', cert('books.test', plain_key, 'books.test', plain_key, False, host='books.test'),
         plain_key)
    # A server reached by its IP address, named by an iPAddress entry only.
    ip_name = (x509.SubjectAlternativeName([x509.IPAddress(ipaddress.ip_address('192.168.1.20'))]), False)
    save('leaf_ip', cert('Books IP server', leaf_key, 'Test Intermediate', inter_key, False,
                         extensions=[ip_name]), leaf_key)
    # The stray root is NOT in the bundle; it is only used as an SD card root in a test.
    # A bundle root whose key no anchor can carry (Ed25519): its anchor is never loaded, so a
    # chain under it keeps missing its signer, and must not be retried more than once.
    broken_key = ec.generate_private_key(ec.SECP256R1())
    save('leaf_from_broken_root', cert('books.test', leaf_key, 'Broken Key Root', broken_key, False,
                                       host='books.test'), leaf_key)
    broken_row = (name('Broken Key Root').public_bytes(), ed25519.Ed25519PrivateKey.generate().public_key()
                  .public_bytes(serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo))
    rows = sorted([(c.subject.public_bytes(), c.public_key().public_bytes(
        serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo))
        for c in (rsa_root, ecc_root, odd_root)] + [broken_row], key=lambda r: r[0])
    table = 4 * len(rows)
    body = b''
    offsets = []
    for subject, spki in rows:
        offsets.append(table + len(body))
        body += struct.pack('<HH', len(subject), len(spki)) + subject + spki
    (OUT / 'bundle.bin').write_bytes(b''.join(struct.pack('<I', o) for o in offsets) + body)


if __name__ == '__main__':
    import sys
    p384_fixtures() if '--p384' in sys.argv[1:] else main()
