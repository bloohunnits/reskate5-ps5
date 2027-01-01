#!/bin/bash
set -e; cd "$(dirname "$0")"
x86_64-w64-mingw32-windres start.rc -O coff -o start.o
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -shared -static-libgcc -s -o api-ms-win-core-debug-minidump-l1-1-0.dll loader.c start.o loader.def -lkernel32 -luser32 -lole32 -lwindowscodecs -luuid
rm start.o; ls -l *.dll
