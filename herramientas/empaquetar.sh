#!/bin/bash
# Compila Linux y Windows (cruzado con MinGW) y deja los paquetes en dist/.
#   herramientas/empaquetar.sh            -> usa la versión del CMakeLists
set -euo pipefail
cd "$(dirname "$0")/.."
VER=$(grep -oP 'project\(TableroDnD VERSION \K[0-9.]+' CMakeLists.txt)
ETQ=$(grep -oP 'VERSION_ETIQUETA "\K[^"]*' CMakeLists.txt)
[ -n "$ETQ" ] && VER="$VER-$ETQ"
rm -rf dist && mkdir -p dist

cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build/linux
cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
ninja -C build/windows

empaquetar() {  # $1 = plataforma, $2 = ejecutable
  local d="dist/TableroDnD-$1"
  mkdir -p "$d"
  cp "$2" "$d/"
  cp -r assets "$d/"
  cp LEEME-JUGADORES.txt LICENCIAS-TERCEROS.md LICENSE "$d/"
  echo "$VER" > "$d/VERSION.txt"
}
empaquetar linux-x64 build/linux/TableroDnD
empaquetar windows-x64 build/windows/TableroDnD.exe
# nombres fijos (sin versión): la tienda enlaza siempre al último release con el mismo nombre de archivo
(cd dist && tar czf "TableroDnD-linux-x64.tar.gz" "TableroDnD-linux-x64")
(cd dist && zip -qr "TableroDnD-windows-x64.zip" "TableroDnD-windows-x64")
(cd dist && sha256sum *.tar.gz *.zip > SHA256SUMS.txt)
ls -lh dist
