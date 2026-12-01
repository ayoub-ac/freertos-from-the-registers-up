#!/bin/sh
# check-all.sh - build every example with -Werror, then run every lab
# in the emulator and check it. Run inside the book's Docker image:
#   docker run --rm -v "$PWD/freertos":/book freertos-book sh tools/check-all.sh
set -eu
BOOK=$(cd "$(dirname "$0")/.." && pwd)
sh "$BOOK/tools/fetch-sources.sh"
python3 "$BOOK/tools/check_width.py"
n=0
for mk in "$BOOK"/code/ch*/*/Makefile; do
    dir=$(dirname "$mk")
    make -s -C "$dir" > /dev/null
    n=$((n + 1))
done
echo "built $n examples"
python3 "$BOOK/tools/emu/labs.py"
echo "check-all: ok"
