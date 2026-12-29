#!/bin/bash
# build.sh RECIPE OUT [PATCH...]: builds only ntdll.dll with Aurora's recipe for
# this Proton, from the same checked sources, optionally with more patches.
set -eo pipefail
recipe=$(realpath "$1"); out=$(realpath -m "$2"); extra=(); for p in "${@:3}"; do extra+=("$(realpath "$p")"); done
cd "$recipe"; srcdir=$recipe/src; mkdir -p "$srcdir" "$out"
. ./PKGBUILD
[ "$pkgrel" = 19 ]
want=" GE-Proton11-9-aarch64.tar.gz $_wine_commit.tar.gz GE-Proton11-9.tar.gz $_staging_commit.tar.gz e813ca5771658b00875924ab88d525322e50d39f.patch
 vk.xml video.xml $_llvm_mingw_archive build-ntdll.sh verify-proton.py wine-sve-guard.patch wine-pulse-cap-8ch.patch arm64x.py
 aurora-steam-native-$_steam_native_commit.tar.gz $_yield_archive "
want=$(echo $want); n=0
for i in "${!source[@]}"; do
  name=${source[i]%%::*}
  [[ " $want " == *" $name "* ]] || continue
  if [[ ${source[i]} == *::* ]]; then curl -fsSL --retry 4 -o "$srcdir/$name" "${source[i]#*::}"; else cp "$name" "$srcdir/"; fi
  echo "${sha256sums[i]}  $srcdir/$name" | sha256sum -c -; n=$((n+1))
done
[ "$n" = "$(wc -w <<<"$want")" ]
mkdir -p "$srcdir"/{llvm-mingw,steam-native,ge}
tar -xf "$srcdir/$_llvm_mingw_archive" -C "$srcdir/llvm-mingw" --strip-components=1
tar -xzf "$srcdir/aurora-steam-native-$_steam_native_commit.tar.gz" -C "$srcdir/steam-native" --strip-components=1
tar -xzf "$srcdir/$_yield_archive" -C "$srcdir/steam-native" --strip-components=1 \
  "aurora-steam-native-$_yield_commit/proton/"{wine-arm64-yield-spin-backoff.patch,test-yield-spin-backoff.sh,yield-spin-backoff-test.c}
for p in "${extra[@]}"; do cp "$p" "$srcdir/steam-native/proton/"; _ntdll_patches+=("$(basename "$p")"); done
# Only the Windows side of ntdll changes: leave out the three Linux libraries.
python3 - "$srcdir/build-ntdll.sh" <<'PY'
import sys
s = open(sys.argv[1]).read()
old = 'dlls/ntdll/ntdll.so dlls/ntdll/aarch64-windows/ntdll.dll \\\n  dlls/winepulse.drv/winepulse.so dlls/win32u/win32u.so'
assert s.count(old) == 1
open(sys.argv[1], 'w').write(s.replace(old, 'dlls/ntdll/aarch64-windows/ntdll.dll'))
PY
export PATH="$srcdir/llvm-mingw/bin:$PATH" AURORA_BUILD_JOBS=$(nproc)
bash "$srcdir/build-ntdll.sh" "$srcdir/ntdll-build" "$srcdir/$_wine_commit.tar.gz" "$srcdir/GE-Proton11-9.tar.gz" \
  "$srcdir/$_staging_commit.tar.gz" "$srcdir/e813ca5771658b00875924ab88d525322e50d39f.patch" \
  "$srcdir/vk.xml" "$srcdir/video.xml" "$srcdir/wine-sve-guard.patch" "$srcdir/wine-pulse-cap-8ch.patch" \
  "$srcdir/steam-native/proton" "${_ntdll_patches[@]}"
built=$srcdir/ntdll-build/ge/wine/build/dlls/ntdll/aarch64-windows/ntdll.dll
tar -xzf "$srcdir/GE-Proton11-9-aarch64.tar.gz" -C "$srcdir/ge" --strip-components=1 --wildcards '*/files/lib/wine/aarch64-windows/ntdll.dll'
python3 "$srcdir/steam-native/proton/ge-proton11-9/verify-ntdll.py" "$srcdir/ge/files/lib/wine/aarch64-windows/ntdll.dll" "$built"
cp "$built" "$out/ntdll.dll"; sha256sum "$out/ntdll.dll"
