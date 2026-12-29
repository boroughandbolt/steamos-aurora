pkgname=bb-proton-fex
pkgdesc='FEX parts of BB Proton'
makedepends=('python' 'pkgconf' 'clang' 'lld' 'llvm' 'patchelf' 'cmake' 'ninja' 'gcc')
_bb_fex=()
for _b in "${_fex_bundled[@]}"; do read -r _n _r _c _p <<<"$_b"; _bb_fex+=("$_n-$_c.tar.gz"); done
_keep GE-Proton11-9-aarch64.tar.gz "$_llvm_mingw_archive" "fex-$_fex_commit.tar.gz" build-fex-wine.sh verify-proton.py "${_bb_fex[@]}"

prepare() {
  mkdir -p "$srcdir"/{bundle,fex-src,llvm-mingw}
  tar -xf "$srcdir/GE-Proton11-9-aarch64.tar.gz" -C "$srcdir/bundle" --strip-components=1
  tar -xf "$srcdir/$_llvm_mingw_archive" -C "$srcdir/llvm-mingw" --strip-components=1
  tar -xf "$srcdir/fex-$_fex_commit.tar.gz" -C "$srcdir/fex-src" --strip-components=1
  local _b _n _r _c _p
  for _b in "${_fex_bundled[@]}"; do
    read -r _n _r _c _p <<<"$_b"
    mkdir -p "$srcdir/fex-src/$_p"
    tar -xzf "$srcdir/$_n-$_c.tar.gz" --strip-components=1 -C "$srcdir/fex-src/$_p"
  done
}

build() {
  bash "$srcdir/build-fex-wine.sh" "$srcdir/fex-wine-build" "$srcdir/fex-src" "$_fex_commit" "$srcdir/llvm-mingw"
  PATH="$srcdir/llvm-mingw/bin:$PATH" python "$srcdir/verify-proton.py" --fex-wine \
    "$srcdir/bundle/files/lib/wine" "$srcdir/fex-wine-build/install/usr/lib/wine"
}

package() {
  local built="$srcdir/fex-wine-build/install/usr/lib/wine" name
  for name in aarch64-unix/libarm64ecfex.so aarch64-unix/libwow64fex.so aarch64-windows/libarm64ecfex.dll aarch64-windows/libwow64fex.dll; do
    install -Dm755 "$built/$name" "$pkgdir/files/lib/wine/$name"
  done
}
