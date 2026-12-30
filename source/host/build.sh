#!/bin/sh
# build.sh FF1 NAME: builds host/NAME.c for this PC, as /tmp/NAME
set -e
cd "$(dirname "$0")/.."
F=$1
mkdir -p /tmp/ff1host
[ -f /tmp/ff1host/ff1.a ] || {
    for f in $(ls $F/src/*.c | grep -vE '/(main|audio|input|ff1core|view3d_world|view3d_battle)\.c'); do
        gcc -O2 -w -I$F/src -I$F/data/generated -c $f -o /tmp/ff1host/$(basename $f .c).o &
    done; wait
    ar rcs /tmp/ff1host/ff1.a /tmp/ff1host/*.o; }
gcc -O1 -g -Wall -fsanitize=address,undefined -I$F/src -I$F/data/generated -Isrc host/$2.c src/context.c src/panel.c src/guide.c \
    src/skip.c src/draw.c src/rpg.c src/font.c /tmp/ff1host/ff1.a -lm -o /tmp/$2
