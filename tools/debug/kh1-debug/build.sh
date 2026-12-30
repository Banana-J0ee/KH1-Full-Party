#!/bin/sh
# Builds build/kh1debug.dll with llvm-mingw (release 20250114, x86_64 UCRT),
# the same compiler as the main mod. Set CC to its x86_64-w64-mingw32-clang.
set -e
cd "$(dirname "$0")"
CC=${CC:-x86_64-w64-mingw32-clang}
mkdir -p build
$CC -O2 -Wall -Wextra -std=c11 -shared -o build/kh1debug.dll src/kh1debug.c \
    -Wl,--subsystem,windows -s -static-libgcc
echo built build/kh1debug.dll
