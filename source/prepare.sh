#!/bin/bash
# prepare.sh PACKAGE_DIR OUR_PATCHES OUT
# Puts Wine together the way Aurora's recipe does, plus our two patches, without
# building it, and saves the parts that BB Proton changes as an archive.
set -euo pipefail
package=$(realpath "$1") ours=$(realpath "$2") out=$(realpath -m "$3")
srcdir=$out/src
mkdir -p "$srcdir"
. "$package/PKGBUILD"
for i in "${!source[@]}"; do
  name=${source[i]%%::*}
  case $name in
    "$_wine_commit.tar.gz"|GE-Proton11-9.tar.gz|"$_staging_commit.tar.gz"|vk.xml|video.xml|"aurora-steam-native-$_steam_native_commit.tar.gz")
      curl -fsSL --retry 3 -o "$srcdir/$name" "${source[i]#*::}"
      echo "${sha256sums[i]}  $srcdir/$name" | sha256sum -c - ;;
  esac
done
mkdir -p "$srcdir/steam-native"
tar -xzf "$srcdir/aurora-steam-native-$_steam_native_commit.tar.gz" -C "$srcdir/steam-native" --strip-components=1
cp "$ours"/wine-arm64ec-*.patch "$srcdir/steam-native/proton/"
grep -q '^perl tools/make_requests' "$package/build-ntdll.sh"
sed '/^perl tools\/make_requests/,$d' "$package/build-ntdll.sh" > "$out/patch-wine.sh"
bash "$out/patch-wine.sh" "$out/work" "$srcdir/$_wine_commit.tar.gz" "$srcdir/GE-Proton11-9.tar.gz" \
  "$srcdir/$_staging_commit.tar.gz" "$package/e813ca5771658b00875924ab88d525322e50d39f.patch" \
  "$srcdir/vk.xml" "$srcdir/video.xml" "$package/wine-sve-guard.patch" "$package/wine-pulse-cap-8ch.patch" \
  "$srcdir/steam-native/proton" "${_ntdll_patches[@]}" \
  wine-arm64ec-auxiliary-iat.patch wine-arm64ec-padded-import-jumps.patch
tar -C "$out/work/ge/wine" -czf "$out/wine-source.tar.gz" server dlls/ntdll dlls/win32u include/wine
