#!/usr/bin/env bash
# qa:description=Comprueba la carga de GTK4 y Vulkan desde vcpkg en Linux
# qa:depends=build-compile
set -euo pipefail
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
build_dir="${QA_BUILD_DIR:-$repo/build/linux}"

if [[ "$(uname -s)" != Linux ]]; then
    echo "SKIP: ldd solo se usa con el binario Linux"
    exit 77
fi

cache="$build_dir/CMakeCache.txt"
installed="$(sed -n 's/^VCPKG_INSTALLED_DIR:[^=]*=//p' "$cache")"
triplet="$(sed -n 's/^VCPKG_TARGET_TRIPLET:[^=]*=//p' "$cache")"
build_type="$(sed -n 's/^CMAKE_BUILD_TYPE:[^=]*=//p' "$cache")"
if [[ -z "$installed" || -z "$triplet" ]]; then
    echo "FAIL: CMake no registró la instalación de vcpkg."
    exit 1
fi
libdir="$installed/$triplet/lib"
if [[ "$build_type" == Debug ]]; then
    libdir="$installed/$triplet/debug/lib"
fi

# Evita mezclar GTK del sistema con un loader de Vulkan de otro árbol.
dependencies="$(ldd -r "$build_dir/transcriptor" 2>&1)"
if [[ "$dependencies" == *'not found'* || "$dependencies" == *'undefined symbol'* ]] ||
   [[ "$dependencies" != *"libgtk-4.so.1 => $libdir/"* ]] ||
   [[ "$dependencies" != *"libvulkan.so.1 => $libdir/"* ]]; then
    printf 'FAIL: dependencias esperadas en %s\n%s\n' "$libdir" "$dependencies"
    exit 1
fi
"$build_dir/transcriptor" --list-backends
