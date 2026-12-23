#!/bin/sh
# Herramientas de todos los perfiles en Debian y Ubuntu. gcovr va en
# build/herramientas para fijar la version.
#     sh tests/instalar_herramientas.sh
set -eu
raiz=$(cd "$(dirname "$0")/.." && pwd)
sudo apt-get update
sudo apt-get install -y cmake ninja-build gcc-14 clang llvm libclang-rt-dev cppcheck \
    valgrind afl++ python3-venv
mkdir -p "$raiz/build/herramientas"
[ -d "$raiz/build/herramientas/venv" ] || python3 -m venv "$raiz/build/herramientas/venv"
"$raiz/build/herramientas/venv/bin/pip" install --quiet gcovr==8.3
python3 "$raiz/tests/qa.py" herramientas
