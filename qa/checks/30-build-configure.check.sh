#!/usr/bin/env bash
# qa:description=Configura CMake (preset linux)
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
preset="${QA_PRESET:-linux}"
cd "$repo" || exit 2
if ! command -v cmake >/dev/null 2>&1; then
    echo "SKIP configure: cmake no instalado"
    exit 77
fi
echo "configure: cmake --preset $preset"
if ! cmake --preset "$preset" 2>&1; then
    echo "FAIL configure: cmake --preset $preset"
    exit 1
fi
echo "OK configure"
