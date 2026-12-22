#!/bin/sh
# Builds the PC test program (the real game code, no board needed).
set -e
cd "$(dirname "$0")"
FLAGS="-O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined"
gcc $FLAGS -c ../mtg_esp_mini/planes.c -o planes.o
g++ -std=c++11 $FLAGS ../mtg_esp_mini/game.cpp ../mtg_esp_mini/api.cpp planes.o host.cpp -o mini-host
rm -f planes.o
echo "built test/mini-host"

# the phone app's server (android/), with the same game code
APP=../android/app/src/main/cpp
gcc $FLAGS -c ../mtg_esp_mini/planes.c -o planes.o
gcc $FLAGS -c $APP/qrcodegen.c -o qr.o
g++ -std=c++17 $FLAGS -I$APP -I../mtg_esp_mini ../mtg_esp_mini/game.cpp ../mtg_esp_mini/api.cpp $APP/app_core.cpp planes.o qr.o app_host.cpp -pthread -o app-host
rm -f planes.o qr.o
echo "built test/app-host"

# the 7" table display's reading and drawing code (table7/)
g++ -std=c++11 $FLAGS ../table7/table.cpp table_host.cpp -o table-host
echo "built test/table-host"
