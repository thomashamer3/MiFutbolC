"""gcov para gcovr en Windows: python gcov_32bits.py <gcov> [argumentos de gcov]

gcov cuenta en 64 bits pero en Windows escribe el JSON con enteros de 32: las
vueltas de PBKDF2 pasan de 2^31, salen negativas y gcovr se detiene. Aca se
devuelven a su valor.
"""
import gzip
import re
import subprocess
import sys
from pathlib import Path


def corregir(texto):
    return re.sub(r'(?<=: )-\d+|(?<=:)-\d+', lambda m: str(int(m.group()) + 2**32), texto)


if __name__ == "__main__":
    assert corregir('{"count": -147753472, "n":-1, "x": 5, "a": "x-3"}') == \
        '{"count": 4147213824, "n":4294967295, "x": 5, "a": "x-3"}'
    r = subprocess.run(sys.argv[1:], check=False)
    for f in Path().glob("*.gcov.json.gz"):
        texto = gzip.decompress(f.read_bytes()).decode("utf-8")
        if re.search(r":\s?-\d", texto):
            f.write_bytes(gzip.compress(corregir(texto).encode("utf-8")))
    sys.exit(r.returncode)
