#!/usr/bin/env bash
# qa:description=Verifica los iconos de estado del tray (e03) y su instalación en CMake
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
icons="$repo/data/icons/hicolor/scalable/apps"

fail() { echo "FAIL tray-icons: $1"; exit 1; }

for icon in anatrans-idle anatrans-working anatrans-done anatrans-error; do
    f="$icons/$icon.svg"
    [ -f "$f" ] || fail "falta $icon.svg"
    grep -q "<svg" "$f" || fail "$icon.svg no es un SVG válido"
done

# Los nombres deben coincidir con los que tray.c declara como IconName.
for icon in anatrans-idle anatrans-working anatrans-done anatrans-error; do
    grep -q "$icon" "$repo/src/tray.c" || fail "tray.c no usa el icono $icon"
done

# Instalación en hicolor vía CMake.
grep -q "data/icons/hicolor" "$repo/CMakeLists.txt" \
    || fail "CMake no instala los iconos"

echo "OK tray-icons: 4 iconos de estado presentes, referenciados e instalados"
