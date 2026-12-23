"""An Android app (.apk): adds files to one and signs it (APK signature scheme v2, with a key made on this device).
converter/apk.py of aynthor-recomps (AGPL-3.0)."""
import hashlib
import json
import os
import secrets
import struct
import zipfile


# ---- the key: RSA 2048, and the certificate Android wants around it
def _prime(bits):
    small = [p for p in range(3, 2000, 2) if all(p % q for q in range(3, int(p ** .5) + 1, 2))]
    while True:
        n = secrets.randbits(bits) | (3 << bits - 2) | 1
        if any(n % p == 0 for p in small):
            continue
        d, s = n - 1, 0
        while d % 2 == 0:
            d, s = d // 2, s + 1
        for _ in range(24):                # Miller-Rabin
            x = pow(secrets.randbelow(n - 3) + 2, d, n)
            if x in (1, n - 1):
                continue
            for _ in range(s - 1):
                x = x * x % n
                if x == n - 1:
                    break
            else:
                break
        else:
            return n


def _der(tag, *parts):
    b = b''.join(parts)
    n = len(b)
    if n < 128:
        size = bytes([n])
    else:
        size = n.to_bytes((n.bit_length() + 7) // 8, 'big')
        size = bytes([128 | len(size)]) + size
    return bytes([tag]) + size + b


def _int(v):
    return _der(2, v.to_bytes(v.bit_length() // 8 + 1, 'big'))


_RSA = _der(0x30, bytes.fromhex('06092a864886f70d010101'), b'\5\0')
_RSA_SHA256 = _der(0x30, bytes.fromhex('06092a864886f70d01010b'), b'\5\0')


def _rsa_sign(key, data):
    digest = _der(0x30, _der(0x30, bytes.fromhex('0609608648016503040201'), b'\5\0'), _der(4, hashlib.sha256(data).digest()))
    m = b'\0\1' + b'\xff' * (256 - 3 - len(digest)) + b'\0' + digest
    return pow(int.from_bytes(m, 'big'), key['d'], key['n']).to_bytes(256, 'big')


def _public(key):
    return _der(0x30, _RSA, _der(3, b'\0', _der(0x30, _int(key['n']), _int(65537))))


def _certificate(key):
    name = _der(0x30, _der(0x31, _der(0x30, bytes.fromhex('0603550403'), _der(12, b'Made on this device'))))
    when = _der(0x30, _der(0x17, b'250101000000Z'), _der(0x18, b'20600101000000Z'))
    tbs = _der(0x30, _int(1), _RSA_SHA256, name, when, name, _public(key))
    return _der(0x30, tbs, _RSA_SHA256, _der(3, b'\0', _rsa_sign(key, tbs)))


def load_key(path):
    """the same key every time, so that a game converted again installs over the old one"""
    try:
        with open(path) as f:
            return json.load(f)
    except FileNotFoundError:
        pass
    while True:
        p, q = _prime(1024), _prime(1024)
        if p != q and (p - 1) % 65537 and (q - 1) % 65537 and (p * q).bit_length() == 2048:
            break
    key = {'n': p * q, 'd': pow(65537, -1, (p - 1) * (q - 1))}
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with os.fdopen(os.open(path + '.new', os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), 'w') as f:
        json.dump(key, f)
    os.replace(path + '.new', path)
    return key


# ---- the .apk
def _p(b):
    return struct.pack('<I', len(b)) + b


def _digest(*sections):
    tops = []
    for get, size in sections:
        for at in range(0, size, 1 << 20):
            c = get(at, min(1 << 20, size - at))
            tops.append(hashlib.sha256(b'\xa5' + struct.pack('<I', len(c)) + c).digest())
    return hashlib.sha256(b'\x5a' + struct.pack('<I', len(tops)) + b''.join(tops)).digest()


def make(base, files, out, key):
    """base.apk + files {name in the apk: path} -> out, signed"""
    tmp = out + '.part'
    with zipfile.ZipFile(base) as src, zipfile.ZipFile(tmp, 'w') as dst:
        def add(name, data, how):
            zi = zipfile.ZipInfo(name, (2025, 1, 1, 0, 0, 0))
            zi.compress_type = how
            if how == zipfile.ZIP_STORED:       # what Android reads in place starts at a multiple of 4
                pad = -(dst.fp.tell() + 30 + len(name.encode()) + 4) % 4
                zi.extra = struct.pack('<HH', 0xd935, pad) + b'\0' * pad
            dst.writestr(zi, data)
        for i in src.infolist():
            if not i.filename.startswith('META-INF/') and not i.is_dir() and i.filename not in files:
                add(i.filename, src.read(i), i.compress_type)
        for name, path in files.items():
            with open(path, 'rb') as f:
                add(name, f.read(), zipfile.ZIP_STORED if name.endswith('.zip') else zipfile.ZIP_DEFLATED)
    with open(tmp, 'rb') as f:
        data = f.read()
    end = data.rindex(b'PK\5\6')
    cd = struct.unpack_from('<I', data, end + 16)[0]

    def part(b, o):
        return lambda at, n: b[o + at:o + at + n]
    digest = _digest((part(data, 0), cd), (part(data, cd), end - cd), (part(data, end), len(data) - end))
    algo = 0x0103   # RSA PKCS#1 v1.5 with SHA-256
    signed = _p(_p(struct.pack('<I', algo) + _p(digest))) + _p(_p(_certificate(key))) + _p(b'')
    signer = _p(signed) + _p(_p(struct.pack('<I', algo) + _p(_rsa_sign(key, signed)))) + _p(_public(key))
    v2 = struct.pack('<I', 0x7109871a) + _p(_p(signer))
    pairs = struct.pack('<Q', len(v2)) + v2
    size = len(pairs) + 24
    block = struct.pack('<Q', size) + pairs + struct.pack('<Q', size) + b'APK Sig Block 42'
    with open(tmp, 'wb') as f:
        for x in (data[:cd], block, data[cd:end], data[end:end + 16], struct.pack('<I', cd + len(block)), data[end + 20:]):
            f.write(x)
    os.replace(tmp, out)
