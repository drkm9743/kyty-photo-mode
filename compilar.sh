#!/bin/sh
# Compila foto.so. Se cambia por renombrado: vale con el juego abierto
cd "$(dirname "$(readlink -f "$0")")" && g++ -std=c++20 -O2 -Wall -Wextra -fPIC -shared -fvisibility=hidden -o foto.so.nuevo foto.cpp && mv foto.so.nuevo foto.so
