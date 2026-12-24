"""Create the private fan port package from an owner-provided disc and ROM."""
import argparse, hashlib, hmac, os
from pathlib import Path
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

DISC = '9be8db03c0f75415373937545786ac6f6b9d12627f0f0584ff9f2f5cd414cf8e'
ROM = '53f43d806fa159fa55f0cadeb88e91a11b9629b90f37d99a5cffae4e1f35580a'

def pack(disc, image, output):
    header = b'IDGT080\x01' + os.urandom(32) + os.urandom(12)
    digest = hashlib.sha256()
    extract = hmac.new(header[8:40],digestmod=hashlib.sha256)
    if disc.stat().st_size != 236940011:
        raise ValueError('Expected the original gds-0033.chd')
    with disc.open('rb') as stream:
        for block in iter(lambda: stream.read(1048576), b''):
            digest.update(block)
            extract.update(block)
    if digest.hexdigest() != DISC:
        raise ValueError('Wrong GD image')
    data = image.read_bytes()
    if len(data) != 33554432 or hashlib.sha256(data).hexdigest() != ROM:
        raise ValueError('Wrong fan build')
    key = hmac.digest(extract.digest(), b'Initial D GBA Tour / 0.8.0 / ROM package\x01','sha256')
    protected = AESGCM(key).encrypt(header[40:],data,header)
    with output.open('xb') as f:
        f.write(header)
        f.write(protected)
    print('Package SHA-256',hashlib.sha256(header+protected).hexdigest())

if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('disc','image','output'):
        p.add_argument(name,type=Path)
    pack(**vars(p.parse_args()))
