#!/bin/sh
# Genera los catálogos para la validación independiente de i18n.
set -e

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo="$(CDPATH= cd -- "$script_dir/.." && pwd)"

if ! msgfmt="$(command -v msgfmt)"; then
    echo "build-mo: falta msgfmt (GNU gettext)." >&2
    exit 1
fi

for po in "$repo"/po/*.po; do
    cmake "-DPO_FILE=$po" "-DLOCALE_DIR=$repo/locale" "-DMSGFMT=$msgfmt" \
        -P "$repo/cmake/BuildCatalog.cmake"
done
