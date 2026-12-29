#!/bin/bash
# build.sh WINE_SOURCE PATCHES OUT, inside Valve's Proton SDK image.
# Builds the three files that BB Proton for PC changes, with the flags from
# Proton 11.0-3's Makefile.in: once as Valve has them (OUT/valve), to compare
# with the files in Proton 11.0-3, and once with the patches (OUT/bb).
set -euo pipefail
src=$(realpath "$1") patches=$(realpath "$2") out=$(realpath -m "$3")
obj=$out/obj
mkdir -p "$obj" "$out/valve" "$out/bb"

common="-O2 -fwrapv -fno-strict-aliasing -ggdb -ffunction-sections -fdata-sections -fno-omit-frame-pointer -ffile-prefix-map=$src=. -Wl,--exclude-libs=libstdc++.a"
wine="-Wno-discarded-qualifiers"
x64="$wine -mcmodel=small -march=nocona -mtune=core-avx2 -mfpmath=sse $common"
x86="$wine -mstackrealign -march=nocona -mtune=core-avx2 -mfpmath=sse $common"
export CCACHE_DISABLE=1 CCACHE_BASEDIR=$src SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-1795447021}
export CC=x86_64-linux-gnu-gcc CXX=x86_64-linux-gnu-g++ LD=x86_64-linux-gnu-ld AR=x86_64-linux-gnu-ar RANLIB=x86_64-linux-gnu-ranlib STRIP=strip
export PKG_CONFIG=x86_64-linux-gnu-pkg-config PKG_CONFIG_LIBDIR=/usr/lib/x86_64-linux-gnu/pkgconfig:/usr/share/pkgconfig
export CFLAGS=$x64 CPPFLAGS=$x64 CXXFLAGS="-std=c++17 $x64" CROSSCFLAGS=$x64
export x86_64_CC=x86_64-w64-mingw32-gcc x86_64_CFLAGS=$x64 x86_64_CPPFLAGS=$x64
export i386_CC=i686-w64-mingw32-gcc i386_CFLAGS=$x86 i386_CPPFLAGS=$x86

cd "$src"
XDG_CACHE_HOME=$obj dlls/winevulkan/make_vulkan -x vk.xml -X video.xml
tools/make_specfiles || true
tools/make_requests
git diff --stat
autoreconf -fi
cd "$obj"
"$src/configure" -C --quiet --prefix="$out/dst" --libdir="$out/dst/lib" --host=x86_64-linux-gnu \
  --enable-werror --with-mingw=gcc --disable-tests --enable-archs=x86_64,i386 --enable-win64

targets=(server/wineserver dlls/ntdll/x86_64-windows/ntdll.dll dlls/ntdll/i386-windows/ntdll.dll)
build() {
  make -j"$(nproc)" "${targets[@]}"
  objcopy -p --strip-debug server/wineserver "$1/wineserver"
  for a in x86_64 i386; do
    mkdir -p "$1/$a-windows"
    objcopy -p --strip-debug --set-section-flags .text=contents,alloc,load,readonly,code \
      "dlls/ntdll/$a-windows/ntdll.dll" "$1/$a-windows/ntdll.dll"
  done
}
build "$out/valve"
for p in "$patches"/valve-*.patch "$patches"/ge-*.patch; do
  echo ":: $(basename "$p")"
  git -C "$src" apply --verbose "$p"
done
build "$out/bb"

for d in valve bb; do
  (cd "$out/$d" && find . -type f -exec sha256sum {} + | sort -k2)
  readelf -V "$out/$d/wineserver" | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1
  for a in x86_64 i386; do
    x86_64-w64-mingw32-objdump -p "$out/$d/$a-windows/ntdll.dll" > "$out/$d-$a.txt"
    sed -n '/\[Ordinal\/Name Pointer\]/,/^$/p' "$out/$d-$a.txt" | grep -oE '[A-Za-z_][A-Za-z0-9_@?$]*$' | sort > "$out/$d-$a.exports"
    head -c 80 "$out/$d/$a-windows/ntdll.dll" | tail -c 16 | grep -qa 'Wine builtin DLL'
  done
done
for a in x86_64 i386; do
  cmp "$out/valve-$a.exports" "$out/bb-$a.exports"
  echo "$a: $(wc -l < "$out/bb-$a.exports") exports, the same with and without the patches"
done
rm -rf "$obj"
