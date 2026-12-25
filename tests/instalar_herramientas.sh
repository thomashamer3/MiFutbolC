#!/bin/sh
# Herramientas de todos los perfiles en Debian y Ubuntu.
#     sh tests/instalar_herramientas.sh
set -eu
raiz=$(cd "$(dirname "$0")/.." && pwd)
sudo apt-get update
sudo apt-get install -y cmake ninja-build gcc-14 clang llvm libclang-rt-dev cppcheck valgrind afl++ golang
go run -C "$raiz/tests/qa" . herramientas
