#!/usr/bin/env bash
# qa:description=Valida i18n: compila catálogos y verifica claves/placeholders
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
build_mo="$repo/scripts/build-mo.sh"
check_i18n="$repo/scripts/check-i18n.sh"
err=0

if [ ! -x "$build_mo" ] && [ ! -f "$build_mo" ]; then
    echo "FAIL i18n: no se encontró $build_mo"
    exit 1
fi
if [ ! -f "$check_i18n" ]; then
    echo "FAIL i18n: no se encontró $check_i18n"
    exit 1
fi

echo "i18n: compilando catálogos con build-mo.sh..."
if ! sh "$build_mo" 2>&1; then
    echo "FAIL i18n: build-mo.sh falló"
    err=1
else
    echo "OK i18n: build-mo.sh"
fi

echo "i18n: verificando con check-i18n.sh..."
if ! sh "$check_i18n" 2>&1; then
    echo "FAIL i18n: check-i18n.sh falló"
    err=1
else
    echo "OK i18n: check-i18n.sh"
fi

exit "$err"
