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

Ejecuta los ejemplos desde la raíz del proyecto. Comprueba primero los
backends disponibles y elige uno con `--backend`. Para Debug sustituye
`linux` por `linux-debug` o `windows` por `windows-debug` en las rutas.

**Linux (Bash)**

```sh
./build/linux/transcriptor --list-backends
./build/linux/transcriptor --backend cpu archivo.mp3
./build/linux/transcriptor --backend vulkan archivo.mp3
```

**Windows (CMD)**

```bat
build\windows\transcriptor.exe --list-backends
build\windows\transcriptor.exe --backend cpu archivo.mp3
build\windows\transcriptor.exe --backend vulkan archivo.mp3
```

En ambos sistemas se admiten `auto`, `cpu`, `openblas`, `vulkan` y `cuda`.
El manifiesto predeterminado incluye BLAS y Vulkan. CUDA requiere una
compilación que la habilite. Para seleccionar Vulkan mediante el entorno,
usa `TRANSCRIBE_BACKEND=vulkan ./build/linux/transcriptor archivo.mp3` en
Bash o `set "TRANSCRIBE_BACKEND=vulkan"` antes de ejecutar el programa en
CMD. En CMD, `set "TRANSCRIBE_BACKEND="` elimina esa preferencia de la sesión.

La selección sigue este orden de prioridad.

```text
--backend > TRANSCRIBE_BACKEND > config.ini > auto
```

En CLI, un backend indicado explícitamente pero inaccesible produce un error.
Esto evita que scripts automatizados crean que se utilizó CUDA cuando realmente
se procesó con CPU. En modo `auto`, sí se permite el fallback documentado.

## Compilación

Sigue la [guía de compilación](COMPILACION.md) para el perfil y sistema
elegidos. CMake instala las dependencias de `vcpkg.json` al configurar.
`ggml[blas]` activa BLAS y `whisper-cpp[vulkan]` habilita `ggml[vulkan]`.
Puedes revisar las opciones de compilación y los paquetes instalados
con los siguientes comandos desde una copia local con vcpkg en `vcpkg/`.

**Linux (Bash)**

```sh
./vcpkg/vcpkg list --x-install-root=vcpkg_installed | grep -Ei '^(openblas|blas|cblas|ggml)'
grep -oE 'GGML_USE_(OPENBLAS|VULKAN)' build/linux/compile_commands.json | sort -u
```

**Windows (CMD)**

```bat
vcpkg\vcpkg.exe list --x-install-root=vcpkg_installed | findstr /i /b "openblas blas cblas ggml"
findstr /i "GGML_USE_OPENBLAS GGML_USE_VULKAN" build\windows\compile_commands.json
```

OpenBLAS funciona en CPU. Vulkan se puede compilar sin GPU y requiere un
controlador compatible para ejecutarse. La opción `--list-backends` comprueba
la disponibilidad en el equipo. Para confirmar el procesamiento, transcribe
un archivo con el backend elegido y revisa el registro.

CUDA requiere la característica `cuda` de `whisper-cpp`, un CUDA Toolkit
compatible, una GPU NVIDIA y su controlador. Si modificas el manifiesto,
vuelve a configurar y compilar el perfil correspondiente.

## Diagnóstico

`--list-backends` informa de si cada backend está disponible y por qué no lo
está. Los estados habituales son:

- `disponible`;
- `no disponible: este binario no fue compilado con ...`;
- `no disponible: no se detectó ...`;
- `no disponible: ... no pudo inicializarse`.

El backend efectivo también se muestra al iniciar una transcripción desde la
CLI y en el log de la GUI.
