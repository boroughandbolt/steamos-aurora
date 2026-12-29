#!/bin/bash
# build.sh OUT: the test program, with llvm-mingw on PATH.
set -eo pipefail
out=$(realpath -m "$1"); cd "$(dirname "$(realpath "$0")")"; mkdir -p "$out"; t=$(mktemp -d)
x86_64-w64-mingw32-clang -O2 -shared -nostdlib -o "$out/x64dll.dll" x64dll.c -Wl,--out-implib,"$t/unused.a"
arm64ec-w64-mingw32-dlltool -m arm64ec -d /dev/stdin -l "$t/libx64dll.a" <<<$'LIBRARY x64dll.dll\nEXPORTS\nadd_x64'
x86_64-w64-mingw32-clang -O2 -c -o "$t/x64part.o" x64part.c
arm64ec-w64-mingw32-clang -O2 -o "$out/iat-test.exe" main.c "$t/x64part.o" "$t/libx64dll.a" -lntdll
arm64ec-w64-mingw32-clang -O2 -Wall -o "$out/sync-test.exe" sync-test.c
x86_64-w64-mingw32-clang -O2 -Wall -mwindows -o "$out/sync-test-x64.exe" sync-test.c  # for a PC, e.g. a Steam Deck; no console window
llvm-readobj --coff-load-config "$out/iat-test.exe" | grep -iE "AuxiliaryIAT|CodeMap|IsEC|Type:|Machine" || true
llvm-objdump -d "$t/x64part.o" | grep -c callq
