"""Generate one private ESP-IDF NVS input file for a new bench unit."""
import argparse
import os
import secrets
from pathlib import Path

def generate(path: Path):
    # Never print keys. Exclusive creation prevents overwriting a live key.
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, 'w') as f:
        f.write('key,type,encoding,value\ngw,namespace,,\n')
        f.write(f'device_id,data,hex2bin,{secrets.token_hex(8)}\n')
        f.write(f'device_secret,data,hex2bin,{secrets.token_hex(32)}\n')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    path = parser.parse_args().output.resolve()
    if Path(__file__).resolve().parents[2] in path.parents:
        parser.error('Keep the private file outside the repository')
    generate(path)
