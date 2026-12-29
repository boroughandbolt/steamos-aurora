# Added to the end of Aurora's aurora-proton PKGBUILD, followed by wine.sh or fex.sh.
# Only the parts that BB Proton changes are built, from the sources and checksums in that recipe.
pkgver=11.9
pkgrel=3
depends=()
_keep() {
  local i name kept=() sums=()
  for i in "${!source[@]}"; do
    name=${source[i]%%::*}
    [[ " $* " == *" $name "* ]] || continue
    kept+=("${source[i]}"); sums+=("${sha256sums[i]}")
  done
  if [[ ${#kept[@]} != $# ]]; then
    echo "expected $# sources, found ${#kept[@]}" >&2
    exit 1
  fi
  source=("${kept[@]}"); sha256sums=("${sums[@]}"); noextract=("${@}")
}
check() { :; }
