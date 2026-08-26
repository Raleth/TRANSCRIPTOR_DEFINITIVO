# Backends de transcripción

Ana-Trans puede seleccionar el backend de ggml/whisper.cpp utilizado para
cargar el modelo y procesar cada lote. La sesión de Whisper se carga una vez
por lote, por lo que todos los archivos de un lote utilizan el mismo backend.

## Backends disponibles

| ID | Nombre | Requisito | Tipo |
|---|---|---|---|
| `cpu` | CPU normal | Soporte CPU de ggml | Siempre disponible |
| `openblas` | CPU + OpenBLAS | ggml BLAS + OpenBLAS accesible | CPU acelerada |
| `cuda` | NVIDIA GPU (CUDA) | ggml CUDA + CUDA/cuBLAS + driver NVIDIA | GPU NVIDIA |
| `vulkan` | GPU (Vulkan) | ggml Vulkan + loader y driver Vulkan | GPU AMD/NVIDIA/Intel |
| `auto` | Automático | Ninguno adicional | Selección automática |

OpenBLAS no es un backend de GPU: sigue ejecutándose en la CPU. Vulkan no es
equivalente a CUDA y no está limitado a tarjetas NVIDIA.

## Compatibilidad por fabricante

La detección distingue entre soporte compilado y acceso real al dispositivo:

1. El backend debe haber sido incluido al compilar ggml.
2. Sus librerías y runtime deben estar disponibles.
3. El dispositivo o contexto debe poder inicializarse.

Reglas específicas:

- **CUDA** solo se activa cuando ggml CUDA está compilado y ggml detecta una
  GPU NVIDIA utilizable. Una Radeon AMD no puede utilizar el backend CUDA.
- **Vulkan** puede utilizar AMD, NVIDIA o Intel si el driver Vulkan funciona.
  Una GPU AMD no debe desactivar Vulkan por el mero hecho de ser AMD.
- **OpenBLAS** solo se activa si la variante BLAS fue compilada y su backend
  puede inicializarse.
- **CPU normal** es el último fallback y debe permanecer disponible.

Por ejemplo, en una máquina con `AMD Radeon RX 5600 XT` y driver `RADV`, CUDA
debe quedar inactivo, mientras que Vulkan puede quedar activo si la compilación
incluye Vulkan y el driver enumera el dispositivo.

## Interfaz gráfica

La selección de backend está disponible únicamente en la pestaña **Preferencias**.
La pestaña de transcripción utiliza automáticamente la preferencia guardada y no
muestra controles para modificarla. Los cuatro backends reales se desactivan con
`gtk_widget_set_sensitive` cuando no son accesibles. El tooltip y el texto de
estado explican el motivo, por ejemplo:

```text
NVIDIA GPU (CUDA) — este binario no fue compilado con CUDA
GPU (Vulkan) — no se detectó un dispositivo Vulkan compatible
```

La opción `auto` usa esta prioridad:

```text
CUDA → Vulkan → OpenBLAS → CPU normal
```

La selección se guarda en:

```ini
[preferences]
transcription-backend=auto
```

## CLI

Consultar el diagnóstico del binario:

```sh
./build/linux/transcriptor --list-backends
```

Seleccionar un backend:

```sh
./build/linux/transcriptor --backend cpu archivo.mp3
./build/linux/transcriptor --backend openblas archivo.mp3
./build/linux/transcriptor --backend cuda archivo.mp3
./build/linux/transcriptor --backend vulkan archivo.mp3
./build/linux/transcriptor --backend auto archivo.mp3
```

También puede utilizarse:

```sh
TRANSCRIBE_BACKEND=vulkan ./build/linux/transcriptor archivo.mp3
```

La prioridad de configuración es:

```text
--backend > TRANSCRIBE_BACKEND > config.ini > auto
```

En CLI, un backend indicado explícitamente pero inaccesible produce un error.
Esto evita que scripts automatizados crean que se utilizó CUDA cuando realmente
se procesó con CPU. En modo `auto`, sí se permite el fallback documentado.

## Compilación

El manifiesto del proyecto (`vcpkg.json`) activa `ggml[blas]`, que resuelve
OpenBLAS automáticamente en Linux mediante los ports `blas` y `cblas`.
También activa `whisper-cpp[vulkan]`, que habilita transitivamente
`ggml[vulkan]` junto con `shaderc` (host), `vulkan` y `vulkan-headers`.
La instalación se ejecuta en **manifest mode**, por lo que no hay que pasar
paquetes individuales a `vcpkg install`:

```sh
cd /ruta/a/TRANSCRIPTOR_DEFINITIVO
./vcpkg/vcpkg install --triplet x64-linux --x-manifest-root=.
cmake --preset linux
cmake --build --preset linux
```

Para comprobar que OpenBLAS y el backend BLAS de ggml se instalaron:

```sh
./vcpkg/vcpkg list | grep -Ei '^(openblas|blas|cblas|ggml)'
find vcpkg_installed/x64-linux -iname '*openblas*' -o -iname '*ggml-blas*'
```

Si el directorio de build ya existía con una configuración anterior, hay que
reconfigurarlo. Si CMake no detecta el backend, se puede regenerar únicamente
el build de Linux:

```sh
rm -rf build/linux
cmake --preset linux
cmake --build --preset linux
```

La activación se confirma buscando `GGML_USE_OPENBLAS` en
`build/linux/compile_commands.json` y ejecutando:

```sh
./build/linux/transcriptor --list-backends
```

La instalación de OpenBLAS no requiere GPU. Vulkan está activado por defecto
en el manifiesto: compila sin GPU, pero solo estará disponible en runtime si
existe un loader y driver Vulkan funcionales (AMD, NVIDIA o Intel).
La activación se confirma buscando `GGML_USE_VULKAN` en
`build/linux/compile_commands.json` y ejecutando `--list-backends`.

CUDA sigue siendo una feature opcional; no debe añadirse al manifiesto salvo
que el equipo disponga del SDK, driver y toolchain necesarios. Si se habilita,
se añade la feature `cuda` a `whisper-cpp` y se vuelve a ejecutar
`vcpkg install` en manifest mode.

CUDA requiere normalmente un CUDA Toolkit compatible con el compilador y no
debe imponerse como dependencia obligatoria en equipos que no lo tengan. Una
distribución puede ofrecer paquetes CPU, Vulkan y CUDA separados.

## Diagnóstico

`--list-backends` informa de si cada backend está disponible y por qué no lo
está. Los estados habituales son:

- `disponible`;
- `no disponible: este binario no fue compilado con ...`;
- `no disponible: no se detectó ...`;
- `no disponible: ... no pudo inicializarse`.

El backend efectivo también se muestra al iniciar una transcripción desde la
CLI y en el log de la GUI.