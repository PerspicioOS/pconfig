#!/bin/sh
# Compila o PConfig e roda os testes automáticos (sem instalar nada).
#   ./build.sh          compila em build/ e roda os testes
#   ./build.sh --run    compila e abre o PConfig
# Para o pacote .deb use ./build-deb.sh.
set -e
cd "$(dirname "$0")"

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPCONFIG_BUILD_TESTS=ON
cmake --build build

if [ "$1" = "--run" ]; then
    exec ./build/pconfig
fi
(cd build && ctest --output-on-failure)
echo
echo "Compilado: build/pconfig   (abrir: ./build/pconfig)"
