#!/usr/bin/env bash
# qa:description=Verifica el .desktop del menú contextual "Transcribir automáticamente" (e02s02)
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
desktop="$repo/data/anatrans.desktop"

if [ ! -f "$desktop" ]; then
    echo "FAIL menu-registration: no existe $desktop"
    exit 1
fi

fail() { echo "FAIL menu-registration: $1"; exit 1; }

# Acción permanente "Transcribir automáticamente" con --auto %F.
grep -q '^\[Desktop Action transcribir-auto\]' "$desktop" \
    || fail "falta la acción transcribir-auto"
grep -q '^\[Desktop Entry\]' "$desktop" \
    || fail "falta la sección [Desktop Entry]"
grep -q '^Actions=.*transcribir-auto' "$desktop" \
    || fail "la acción no está registrada en Actions="
grep -A5 '^\[Desktop Action transcribir-auto\]' "$desktop" | grep -q '^Exec=.*--auto %F' \
    || fail "la acción no ejecuta 'transcriptor --auto %F'"

# MIME types de audio/vídeo declarados (sin ellos la opción no aparece).
grep -q '^MimeType=.*audio/' "$desktop" || fail "falta MimeType de audio"
grep -q '^MimeType=.*video/' "$desktop" || fail "falta MimeType de vídeo"

# Sintaxis válida si la herramienta está instalada.
if command -v desktop-file-validate >/dev/null 2>&1; then
    desktop-file-validate "$desktop" || fail "desktop-file-validate reporta errores"
fi

# BUG-2026-09-15T164500: Plasma 6 solo lanza el servicemenu si el .desktop
# es ejecutable (o root-owned). Debe ser 755 en el repo y en la instalación.
# ponytail: verificamos la copia por usuario si existe; otras ubicaciones
# quedan fuera del alcance del check.
[ -x "$repo/data/anatrans-servicemenu.desktop" ] \
    || fail "anatrans-servicemenu.desktop sin bit de ejecución (Plasma 6 lo exige)"
installed="$HOME/.local/share/kio/servicemenus/anatrans-servicemenu.desktop"
if [ -f "$installed" ] && [ ! -x "$installed" ]; then
    fail "copia instalada sin bit de ejecución: chmod +x $installed"
fi

echo "OK menu-registration: acción 'Transcribir automáticamente' registrada con --auto %F y MIME types"
