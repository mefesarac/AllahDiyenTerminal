#!/usr/bin/env bash
# Derleme betigi. Veri dizini bu klasorun altindaki data/ olarak gomulur.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
${CC:-cc} -O2 -std=c11 -Wall -Wextra -Wpedantic \
    -DDATA_DIR="\"$PWD/data\"" -o ayet_hadis src/ayet_hadis.c
echo "derlendi: $PWD/ayet_hadis"
