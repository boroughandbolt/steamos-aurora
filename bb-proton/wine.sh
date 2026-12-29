pkgname=bb-proton-wine
pkgdesc='Wine parts of BB Proton: Aurora Proton with two more ARM64EC changes'
makedepends=('autoconf' 'bison' 'flex' 'perl' 'python' 'pkgconf' 'clang' 'lld' 'llvm' 'patchelf' 'gcc'
             'freetype2' 'fontconfig' 'dbus' 'libglvnd' 'vulkan-icd-loader' 'libpulse' 'systemd-libs' 'alsa-lib')
_keep GE-Proton11-9-aarch64.tar.gz "$_wine_commit.tar.gz" GE-Proton11-9.tar.gz "$_staging_commit.tar.gz" \
  e813ca5771658b00875924ab88d525322e50d39f.patch vk.xml video.xml "$_llvm_mingw_archive" build-ntdll.sh \
  verify-proton.py wine-sve-guard.patch wine-pulse-cap-8ch.patch "aurora-steam-native-$_steam_native_commit.tar.gz"
_bb_patches=(wine-arm64ec-auxiliary-iat.patch wine-arm64ec-padded-import-jumps.patch
  # from GE-Proton11-20 (patches/wine-hotfixes/pending) and Valve's Wine
  ge-server-dont-leak-the-unix-name-of-opened-files.patch
  ge-server-dont-walk-the-window-list-from-a-window-that-isnt-in-it.patch
  ge-server-keep-request-status-when-dropping-stale-fd.patch
  ge-server-keep-owned-ntsync-mutex-until-owner-releases-or-dies.patch
  ge-ntdll-heap-reuse-free-blocks-of-partially-used-lfh-groups.patch
  valve-ntdll-ignore-semaphore-errors.patch
  valve-ntdll-threadpool-worker-timeout.patch
  ge-ntdll-take-in-flight-alert-when-wait-on-address-times-out.patch)

prepare() {
  mkdir -p "$srcdir"/{bundle,llvm-mingw,steam-native}
  tar -xf "$srcdir/GE-Proton11-9-aarch64.tar.gz" -C "$srcdir/bundle" --strip-components=1
  tar -xf "$srcdir/$_llvm_mingw_archive" -C "$srcdir/llvm-mingw" --strip-components=1
  tar -xzf "$srcdir/aurora-steam-native-$_steam_native_commit.tar.gz" -C "$srcdir/steam-native" --strip-components=1
  local patch
  for patch in "${_bb_patches[@]}"; do cp "$startdir/$patch" "$srcdir/steam-native/proton/"; done
}

build() {
  local ge="$srcdir/bundle/files" built="$srcdir/ntdll-build/ge/wine/build" name
  PATH="$srcdir/llvm-mingw/bin:$PATH" bash "$srcdir/build-ntdll.sh" "$srcdir/ntdll-build" \
    "$srcdir/$_wine_commit.tar.gz" "$srcdir/GE-Proton11-9.tar.gz" \
    "$srcdir/$_staging_commit.tar.gz" "$srcdir/e813ca5771658b00875924ab88d525322e50d39f.patch" \
    "$srcdir/vk.xml" "$srcdir/video.xml" "$srcdir/wine-sve-guard.patch" "$srcdir/wine-pulse-cap-8ch.patch" \
    "$srcdir/steam-native/proton" "${_ntdll_patches[@]}" "${_bb_patches[@]}"
  _verify_ntdll
  python "$srcdir/verify-proton.py" "$ge/lib/wine/aarch64-unix/winepulse.so" "$built/dlls/winepulse.drv/winepulse.so"
  python "$srcdir/verify-proton.py" "$ge/lib/wine/aarch64-unix/win32u.so" "$built/dlls/win32u/win32u.so"
  python "$srcdir/verify-proton.py" --executable "$ge/bin-arm64/wineserver" "$built/server/wineserver"
  for name in libfreetype.so.6 libfontconfig.so.1 libdbus-1.so.3 libEGL.so.1 libvulkan.so.1 liblsteamclient_overlay_bridge.so.1; do
    grep -aFq "$name" "$built/dlls/win32u/win32u.so"
  done
  grep -aFq /dev/ntsync "$built/dlls/ntdll/ntdll.so" "$built/server/wineserver"
  bash "$srcdir/steam-native/proton/test-yield-spin-backoff.sh" "$srcdir/ntdll-build/ge/wine"
}

package() {
  local built="$srcdir/ntdll-build/ge/wine/build" to="$pkgdir/files"
  install -Dm755 "$built/dlls/ntdll/aarch64-windows/ntdll.dll" "$to/lib/wine/aarch64-windows/ntdll.dll"
  install -Dm755 "$built/dlls/ntdll/ntdll.so" "$to/lib/wine/aarch64-unix/ntdll.so"
  install -Dm755 "$built/dlls/winepulse.drv/winepulse.so" "$to/lib/wine/aarch64-unix/winepulse.so"
  install -Dm755 "$built/dlls/win32u/win32u.so" "$to/lib/wine/aarch64-unix/win32u.so"
  install -Dm755 "$built/server/wineserver" "$to/bin-arm64/wineserver"
}
