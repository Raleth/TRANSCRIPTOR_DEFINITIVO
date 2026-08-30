#!/usr/bin/env bash
# qa:description=Compila el proyecto (preset linux)
# qa:depends=build-configure
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
preset="${QA_PRESET:-linux}"
cd "$repo" || exit 2
if ! command -v cmake >/dev/null 2>&1; then
    echo "SKIP compile: cmake no instalado"
    exit 77
fi
echo "compile: cmake --build --preset $preset"
if ! cmake --build --preset "$preset" 2>&1; then
    echo "FAIL compile: cmake --build --preset $preset"
    exit 1
fi
echo "OK compile"
