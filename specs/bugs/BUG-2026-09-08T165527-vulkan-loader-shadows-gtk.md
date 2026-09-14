# BUG-2026-09-08T165527: La libvulkan de vcpkg ensombrece la del sistema y rompe GTK4

## Problem

Al lanzar el binario GUI:

```
./transcriptor: symbol lookup error: /usr/lib/libgtk-4.so.1: undefined symbol: vkCreateWaylandSurfaceKHR
```

Comportamiento esperado: la GUI arranca normalmente (el proyecto fuerza `GDK_BACKEND=x11`).

Reproducción: ejecutar `./build/linux/transcriptor` sin argumentos. Falla siempre al inicio.

## Root Cause Analysis

- El ejecutable enlaza directamente `-lvulkan` porque el `gtk4.pc` del sistema lo declara en `Libs` y el build usa `pkg_check_modules(GTK4 ... IMPORTED_TARGET gtk4)`.
- El RUNPATH del ejecutable apunta primero a `vcpkg_installed/x64-linux/lib`, así que `libvulkan.so.1` se resuelve a la copia de vcpkg (instalada por la feature `vulkan` del port `whisper-cpp`), no a `/usr/lib/libvulkan.so.1`.
- El loader de Vulkan de vcpkg se compila **sin** soporte Wayland WSI: no exporta `vkCreateWaylandSurfaceKHR` (verificado con `nm -D`: 0 coincidencias).
- El GTK4 del sistema (4.22, compilado con Wayland+Vulkan) sí referencia ese símbolo; al estar ya cargada la libvulkan de vcpkg con ese soname, GTK la reutiliza y falla la resolución en carga (BIND_NOW).
- Verificación experimental: `LD_PRELOAD=/usr/lib/libvulkan.so.1 ./build/linux/transcriptor --help` arranca correctamente y detecta la GPU (`ggml_vulkan: Found 1 Vulkan devices`). Es decir, la GPU de ggml funciona igual con el loader del sistema (superset del de vcpkg).

**Causa raíz**: dos copias incompatibles de `libvulkan.so.1` en el mismo proceso; el orden del RUNPATH elige la incompleta (vcpkg) para todo el proceso.

Riesgo: Bajo. No afecta datos; es un fallo de enlace en tiempo de carga.

Security impact: NONE — no se identificó ruta de explotación.

## Fix Approach

Asegurar que el proceso cargue **una sola** libvulkan: la del sistema (completa, con WSI Wayland y X11). Cambio mínimo: anteponer el directorio multiarch del sistema (`/usr/lib/x86_64-linux-gnu`) al RUNPATH del ejecutable, antes de la ruta de vcpkg. No se toca vcpkg ni whisper; la GPU sigue funcionando vía el loader del sistema.

Módulos afectados: solo `CMakeLists.txt` (opciones de enlace) y un check en `qa/checks/`.

## TDD Fix Plan

1. **RED**: Crear `qa/checks/vulkan-loader-system.check.sh` que verifique que `ldd build/linux/transcriptor | grep libvulkan` resuelve a `/usr/lib` (no a `vcpkg_installed`).
   **GREEN**: En `CMakeLists.txt`, añadir al ejecutable `target_link_options(transcriptor PRIVATE -Wl,-rpath,/usr/lib/x86_64-linux-gnu)` antes del enlace de vcpkg, para que el directorio del sistema quede primero en el RUNPATH.
   **verify**: `cmake --build --preset linux && ./test.sh --check vulkan-loader-system`

2. **RED**: El mismo check (o el flujo de arranque) debe confirmar que el binario arranca sin `symbol lookup error`.
   **GREEN**: (cubierta por el cambio anterior; sin código adicional)
   **verify**: `./build/linux/transcriptor` arranca la GUI sin error; `ldd` muestra una única `libvulkan.so.1 => /usr/lib/...`.

**REFACTOR**: Ninguno necesario; un cambio de una línea más su check.

## Acceptance Criteria

- [ ] `ldd build/linux/transcriptor` resuelve `libvulkan.so.1` a la librería del sistema.
- [ ] `./build/linux/transcriptor` arranca sin `symbol lookup error`.
- [ ] `ggml_vulkan` sigue detectando la GPU (aceleración Vulkan intacta).
- [ ] `./test.sh` pasa completo (checks y tests existentes incluidos).

## Resolution

Fix aplicado y verificado (2026-09-08): `target_link_options` añade `/usr/lib/<arch>` al inicio del RUNPATH en `CMakeLists.txt`; check `qa/checks/45-build-vulkan-loader.check.sh` (depende de build-compile). `ldd` resuelve `libvulkan.so.1 => /usr/lib/libvulkan.so.1`; el binario arranca sin error y `ggml_vulkan` detecta la GPU. `./test.sh`: 7/7 checks PASS, 6/6 ctest PASS.
