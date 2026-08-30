#!/usr/bin/env bash
# qa:description=Verifica espacios y parches (git diff --check)
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
cd "$repo" || exit 2
err=0
if ! git diff --check 2>&1; then
    echo "FAIL whitespace: git diff --check encontró errores"
    err=1
else
    echo "OK whitespace: git diff --check"
fi
if ! git diff --cached --check 2>&1; then
    echo "FAIL whitespace: git diff --cached --check encontró errores"
    err=1
else
    echo "OK whitespace: git diff --cached --check"
fi
exit "$err"
