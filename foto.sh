#!/bin/sh
# Guarda lo que hay en pantalla en Imágenes/GTA VI. Lo llama foto.so cuando el juego pide una captura.
D="${FOTO_DIR:-$(xdg-user-dir PICTURES)/GTA VI}"
mkdir -p "$D" || exit 1
F="$D/GTA VI $(date +'%Y-%m-%d %H.%M.%S.%N' | cut -c1-23).png"
timeout 15 spectacle -b -n -f -o "$F" >/dev/null 2>&1
for i in 1 2 3 4 5 6 7 8 9 10; do [ -s "$F" ] && exit 0; sleep .1; done
exit 1
