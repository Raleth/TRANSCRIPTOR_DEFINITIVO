#!/usr/bin/env bash
# qa:description=Verifica que libvulkan resuelva a la del sistema (no a vcpkg), BUG-2026-09-08T165527
# qa:depends=build-compile
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
bin="$repo/build/linux/transcriptor"

if [ ! -x "$bin" ]; then
    echo "FAIL vulkan-loader-system: no existe $bin"
    exit 1
fi

# El loader de Vulkan de vcpkg carece de WSI Wayland; si GTK4 del sistema
# lo carga, falla con "undefined symbol: vkCreateWaylandSurfaceKHR".
# Ver BUG-2026-09-08T165527.
if ldd "$bin" | grep -q 'libvulkan.so.1.*vcpkg_installed'; then
    echo "FAIL vulkan-loader-system: libvulkan resuelve a vcpkg_installed (debe ser la del sistema)"
    ldd "$bin" | grep libvulkan
    exit 1
fi

echo "OK vulkan-loader-system: libvulkan resuelve fuera de vcpkg_installed"
ldd "$bin" | grep libvulkan
