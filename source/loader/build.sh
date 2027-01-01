#!/bin/bash
# Builds the loader DLL. Needs mingw-w64 (x86_64-w64-mingw32-gcc).
set -e; cd "$(dirname "$0")"
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -shared -static-libgcc -s -o api-ms-win-core-debug-minidump-l1-1-0.dll loader.c loader.def -lkernel32 -luser32
