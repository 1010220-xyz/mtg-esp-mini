#!/bin/sh
# Builds the PC test program (the real game code, no board needed).
set -e
cd "$(dirname "$0")"
FLAGS="-O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined"
gcc $FLAGS -c ../mtg_esp_mini/planes.c -o planes.o
g++ -std=c++11 $FLAGS ../mtg_esp_mini/game.cpp ../mtg_esp_mini/api.cpp planes.o host.cpp -o mini-host
rm -f planes.o
echo "built test/mini-host"
