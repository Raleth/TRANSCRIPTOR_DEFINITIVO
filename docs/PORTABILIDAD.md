# Portabilidad de Ana-Trans antes de la migración modular

> Esta matriz conserva el historial previo a la separación por módulos. Para la revisión vigente, consulta el [informe técnico](MIGRACION_MULTIPLATAFORMA.md) y el [inventario comparado](INVENTARIO_FUNCIONES.md).

La revisión inicial cubrió 239 definiciones de la aplicación y la CLI para Linux y Windows x64. El [inventario original](INVENTARIO_ORIGINAL.csv) conserva sus responsabilidades y la evidencia histórica. Las pruebas se ejecutaron por funcionalidad.

## Entorno

| Sistema | Compilador | GPU | Directorios |
|---|---|---|---|
| Manjaro Linux x64 | GCC, Ninja | AMD Radeon RX 5600 XT | `build/linux`, `build/linux-debug` |
| Windows 11 x64 | MSVC 19.44, Ninja | Intel UHD Graphics | `build/windows`, `build/windows-debug` |

Los cambios se hicieron en Linux y se verificó la réplica por Syncthing antes de compilar en Windows. Los resultados de cada sistema permanecen en su carpeta local del proyecto. La [guía de compilación](COMPILACION.md) describe los requisitos y presets.

## Matriz de resultados

| Funcionalidad | Linux x64 | Windows x64 | Evidencia |
|---|---|---|---|
| Configuración, compilación y enlace | Release y Debug | Release y Debug | Ejecutables nativos en los cuatro perfiles |
| CTest | 7 de 7 por perfil | 7 de 7 por perfil | Backend, controlador, instalación, descarga, catálogos, diseño y portabilidad |
| QA de repositorio | 7 controles y CTest | Se ejecutó CTest nativo | `./test.sh` usa Bash y utilidades de Linux |
| Arranque e instalación local | Correctos | Correctos | `--list-backends` y transcripción desde el prefijo instalado |
| Modelo `small` y VAD | Descarga en perfil vacío | Descarga en perfil vacío | 487.601.967 bytes y 885.098 bytes, verificados antes de publicar |
| Modelo `medium` | Caché local | Descarga en perfil vacío | 1.533.763.059 bytes, transcripción con Vulkan y TXT coincidente |
| Modelo predeterminado `large-v3-turbo` | Caché local | Descarga en perfil vacío | Idioma automático y DOCX |
| Reutilización de modelos | Correcta | Correcta | Archivos ya descargados y URL de VAD inaccesible. La red siguió disponible durante la prueba |
| Voz sintética | Correcta | Correcta | Mismo archivo WAV y mismo texto en CPU, OpenBLAS solicitado y Vulkan |
| Descarga de yt-dlp | `yt-dlp_linux` | `yt-dlp.exe` | Instalación y verificación SHA-256 en perfil vacío |
| Vídeo público | Correcto | Correcto | Descarga con `--url`, conversión de WebM a WAV, VAD, transcripción Vulkan y TXT |
| Corte de transferencia | Error y limpieza | Error y limpieza | Servidor local cerró la respuesta tras 8 de 100.000 bytes. Sin instalación parcial. El reintento real funcionó en ambos |
| Archivo, carpeta y Unicode | Correctos | Correctos | `Grabación 東京/Voz ñ 東京.wav`, salida en `Resultados 東京` |
| TXT, Markdown, LaTeX y DOCX | Correctos | Correctos | Texto coincidente. DOCX verificado como ZIP y XML |
| PDF | Correcto | Correcto | Texto extraído con `pdftotext`. El espaciado del título varió entre fuentes |
| Configuración y precedencia | Correctas | Correctas | `portability_test` guardó y leyó preferencias, comprobó variables de entorno y rechazó un modelo truncado |
| Idioma de interfaz y RTL | Correctos en pruebas | Correctos en pruebas | Catálogos y metadatos. La comprobación visual queda pendiente |
| Controlador | Correcto en pruebas | Correcto en pruebas | Simulación con ejecutable C, descarga antes del procesamiento, rechazo de trabajo simultáneo y evento de finalización |
| Errores de entrada y herramientas | Correctos | Correctos | Archivo ausente, URL inválida, modelo ausente, FFmpeg y yt-dlp inexistentes, destino inválido y backend desconocido |
| `--auto` sin GUI activa | Correcto | Correcto | Windows procesa el lote directamente. Linux conserva la integración con la instancia activa |
| Limpieza tras interrupción | SIGINT, código 130 | Pendiente de prueba de señal de consola | En Linux se verificó que el directorio temporal quedó vacío |

La prueba pública utilizó [una intervención del Internet Hall of Fame en Wikimedia Commons](https://commons.wikimedia.org/wiki/File:Internet_Hall_of_Fame_Induction_2014-_Dorcas_Muthoni.webm). La salida final fue idéntica en ambos equipos. El SHA-256 del TXT fue `f91d080430a6e87868281756f346da97cbf5413a6159b981d8fb60f1cc3272a8`.

## Cambios principales

- La CLI descarga el modelo seleccionado al faltar. La GUI conserva la descarga de los modelos del modo sencillo en un hilo de trabajo. La aplicación comprueba los archivos nuevos por SHA-256 y utiliza el tamaño del modelo para detectar cachés truncadas.
- Windows usa WinHTTP para los modelos y las herramientas, y CreateProcessW para FFmpeg y yt-dlp. En Linux se conservan curl, wget o wget2 y GLib. Las URLs se pasan como argumentos.
- Los archivos se descargan a rutas temporales únicas y se publican tras verificarlos. Un error de red o de integridad retira la descarga parcial.
- Se adaptaron las rutas de datos y configuración, los argumentos UTF-8 y la escritura de documentos. La instalación de Windows incluye FFmpeg, sus DLL y los recursos de la aplicación.
- Se sustituyeron las pruebas de descarga que requerían shell por un ejecutable C y se añadieron pruebas de rutas, ajustes, errores de escritura y modelos truncados.

## Reproducción

En Linux, prepara el clon de vcpkg según la guía. En Windows, ejecuta los comandos desde el entorno de MSVC x64.

```sh
./build.sh linux
./build.sh linux --debug
./test.sh
./build/linux/transcriptor --list-backends
./build/linux/transcriptor --backend vulkan --url "https://upload.wikimedia.org/wikipedia/commons/9/94/Internet_Hall_of_Fame_Induction_2014-_Dorcas_Muthoni.webm"
```

```bat
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
build\windows\transcriptor.exe --list-backends
build\windows\transcriptor.exe --backend vulkan --url "https://upload.wikimedia.org/wikipedia/commons/9/94/Internet_Hall_of_Fame_Induction_2014-_Dorcas_Muthoni.webm"
```

Para reproducir el primer uso sin alterar las preferencias personales, usa dos directorios nuevos con `ANATRANS_CONFIG_DIR` y `ANATRANS_DATA_DIR`. Para seleccionar el modelo pequeño, guarda `config.ini` en el primero con el contenido siguiente. Para el modelo predeterminado, deja el directorio vacío.

```ini
[preferences]
easy-model=small
```

## Límites de la verificación

- La revisión visual y los recorridos interactivos de la GUI quedan a cargo de Dalel. Quedan por comprobar la entrega a una instancia activa de Linux y la descarga automática conjunta de los tres modelos desde la interfaz.
- CUDA no estaba disponible. La selección explícita devolvió un error controlado. Whisper puede habilitar BLAS también al pedir CPU. Las pruebas de CPU y OpenBLAS verifican los recorridos solicitados y el cálculo BLAS, sin demostrar aislamiento de la biblioteca.
- La prueba de corte de red cubrió una transferencia de yt-dlp y su reintento. Los casos de sustitución de modelos y VAD comparten las operaciones de transferencia y verificación. Se probaron las descargas reales con WinHTTP y curl. Quedan por probar las alternativas wget y wget2 sin curl.
