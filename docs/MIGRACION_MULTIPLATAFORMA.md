# Migración de Ana-Trans a módulos C17 para Linux y Windows

**Revisión del 31 de diciembre de 2026 · Linux x64 y Windows 11 x64**

CMake selecciona una implementación de cada una de las **ocho interfaces de plataforma**. En ambos destinos se compilan 22 archivos C comunes y ocho del sistema elegido. Las 15 funciones mixtas del producto y las cuatro de pruebas se resolvieron mediante extracción, valores de configuración o una API común. Quedan **cero funciones mixtas y cero directivas de selección del sistema** en los archivos C y encabezados propios.

Se verificaron compilación, enlace, instalación y transcripción real en ambos equipos. La validación ampliada de Linux pasó 14 de 14 pruebas. En Windows pasaron 13 y quedó una omitida en cada perfil. La sesión de OpenSSH del mini PC carece de un escritorio interactivo. La apertura visual de la ventana de Windows queda pendiente.

## Alcance y punto de partida

Se conservó una copia de los archivos locales antes de refactorizar. La referencia es esa copia de `feat/system-tray` con `HEAD` en `627028c`, incluidos los cambios locales previos. El último commit por sí solo no refleja dicho estado. Ya había cambios sin confirmar, entre ellos altas de código, pruebas y documentación, y bajas de elementos de la bandeja. Se respetaron esos cambios. Las comparaciones siguientes excluyen dependencias descargadas, compilados, cachés y catálogos generados.

La auditoría cubrió `src`, `qa`, los dos `CMakeLists.txt`, los scripts CMake, presets y manifiestos de vcpkg, utilidades de construcción, recursos, documentación y scripts de comprobación. Se revisaron los tipos, la propiedad de los recursos, las variables globales, los callbacks, el preprocesador y la relación entre bibliotecas y ejecutables. El código propio sigue en C17. No se modificaron bibliotecas de terceros, versiones de dependencias, perfiles de usuario ni reglas de sincronización.

| Elemento de código propio | Antes | Después |
|---|---:|---:|
| Fuentes C del producto en el árbol | 21 | 38 |
| Encabezados del producto | 16 | 24 |
| Fuentes C de pruebas y auxiliares | 8 | 15 |
| Definiciones C del producto | 239 | 263 |
| Definiciones C de QA | 38 | 61 |
| Bloques que seleccionaban el sistema en el producto / QA | 20 / 3 | 0 / 0 |

Se cuentan definiciones, no declaraciones. Una función nativa con dos implementaciones suma dos filas en el árbol y se selecciona solo una por destino. Hay 233 definiciones universales, 14 exclusivas de Linux y 16 de Windows en el producto. QA aporta 55, cuatro y dos respectivamente.

### Trazabilidad de cada función

- El [índice navegable](INVENTARIO_FUNCIONES.md) enlaza las definiciones vigentes y muestra **las 19 funciones mixtas con su destino**.
- El [inventario inicial](INVENTARIO_ORIGINAL.csv) incluye las 277 definiciones anteriores, archivo, línea original, categoría, ámbito, firma, dependencias, acción y destino actual. Conserva las anotaciones históricas de las 239 funciones de producto.
- El [inventario actual](INVENTARIO_ACTUAL.csv) incluye procedencia, referencias propias, llamadas indirectas, destinos posibles, dependencias transitivas, API externas y estado compartido. La migración cerró con 324 definiciones. El [inicio automático por carpeta](ARQUITECTURA.md#entrada-de-carpetas) sustituyó `set_files` por `controller_start_folder` y añadió dos funciones de prueba. El inventario actualizado reúne 326 definiciones.

Se extrajeron las definiciones y referencias del árbol sintáctico de las unidades compiladas con las opciones del proyecto. Se completaron las ramas exclusivas de Windows desde sus fuentes y se verificó el enlace en MSVC. Las referencias a callbacks expresan posibilidades de ejecución. La tabla de pruebas especifica las rutas que se ejercitaron de hecho.

## Arquitectura inicial y problemas encontrados

La CLI y GTK ya compartían la conversión, la transcripción, los modelos y los escritores. `launch.c` y `transfer.c` ya constituían puntos de entrada comunes. El problema era que la selección de la implementación seguía repartida dentro de ellos y en otros módulos. El encabezado `resource_path.h` incluso ejecutaba código nativo dentro de una función `static inline` e introducía `windows.h` en sus consumidores.

| Zona inicial | Dependencia que atravesaba el módulo | Resolución |
|---|---|---|
| `main.c` | Argumentos Unicode, sesión gráfica, ayuda y entrega de `--auto` | Tres contratos de aplicación. Se comparte el análisis de argumentos y el lote local. |
| `launch.c` y `transfer.c` | Espera POSIX, procesos y tuberías Win32, herramientas externas y WinHTTP | Se separaron ejecución y transporte. Los consumidores comparten validación y tratamiento del resultado. |
| `resource_path.h`, `config.c` y `download.c` | Ubicación del binario, extensión, nombre del recurso y permisos | Solo la consulta del ejecutable es nativa. Los nombres y permisos proceden de CMake. |
| `cleanup.c` | Descriptores, señales, rutas y borrado de temporales | Ciclo de vida común, con bloqueo opaco y vigilancia nativa. |
| `i18n.c` y `fmt_docx.c` | Entorno de gettext y apertura de ZIP con rutas Unicode | Solo el cambio del entorno requiere dos versiones. Se verificó la entrada UTF-8 de `zip_open` en la libzip instalada y se unificó DOCX. |
| Construcción de QA | Varias pruebas recompilaban módulos de producción con definiciones distintas | Se enlazan las mismas bibliotecas que usa la aplicación. El test de backend comprueba la capacidad publicada por GGML. |

### Qué permanece compartido

`main.c` decide entre CLI y GUI. La primera procesa argumentos, carpetas y URL. La segunda usa `AppState` para la cola y las preferencias. `controller.c` copia las entradas de `ControllerJob`, coordina un trabajador y devuelve eventos al hilo principal. Los dos caminos llegan a `process_run_batch`. Este crea los temporales, abre una `WhisperSession` por lote, llama a FFmpeg mediante `audio.c` y pasa el documento al `FormatWriter` elegido. `ProcessReport` y los datos de progreso se consumen durante el callback.

Se conservan una sola implementación de configuración, validaciones, catálogo y adquisición de modelos, cola, política de descarga, detección de backends, transcripción y formatos TXT, Markdown, LaTeX, DOCX y PDF. Los punteros a funciones existentes sirven para eventos, progreso, traducciones y escritores. Ninguno decide qué sistema operativo se está ejecutando.

## Contratos internos y propiedad de recursos

Cada pareja incluye el mismo encabezado. Los ocho encabezados definen **12 operaciones nativas por destino**. Dos funciones de apoyo, `app_process_local` e `i18n_is_c_locale`, se implementan una sola vez en el código común. `app_auto_help` es una cadena estática del adaptador. Las firmas compartidas utilizan C, GLib y tipos del proyecto.

| Contrato y operación | Linux | Windows | Resultado y responsabilidad |
|---|---|---|---|
| [Argumentos](../src/app/arguments_platform.h) · `app_arguments` | `g_strdupv` conserva los bytes originales | `g_win32_get_command_line` recupera la línea Unicode | El vector original es prestado. La copia terminada en NULL se libera con `g_strfreev`. |
| [Modo automático](../src/app/app_platform.h) · `auto_transcribe` | Envía las URI ordenadas mediante `org.freedesktop.Application.Open` sin arrancar una aplicación. Sin bus o destinatario usa el lote local. | Usa el mismo lote local, también con una ventana ya abierta. | Rutas prestadas y código CLI. Un error de entrega incierto se comunica para evitar duplicar el lote. |
| [Escritorio](../src/app/desktop_platform.h) · `desktop_prepare` | Comprueba `DISPLAY` y configura X11, incluido XWayland. | Comprueba si la estación del proceso es visible mediante User32. | Se invoca antes de GTK. Devuelve falso si falta el entorno. La CLI funciona sin escritorio. |
| [Ejecución](../src/launch/launch_platform.h) · `launch_execute` | `g_spawn_sync` y decodificación del estado de espera | `CreateProcessW`, argumentos UTF-16, tubería, espera y cierre de identificadores | Sin intérprete de comandos. `TRUE` indica que se obtuvo el estado del hijo, incluso si es distinto de cero. El llamador libera la salida con `g_free`. Un fallo devuelve `G_SPAWN_ERROR`. |
| [Recursos](../src/resources/resources_platform.h) · `resources_executable_path` | Enlace `/proc/self/exe` | `GetModuleFileNameW` y conversión UTF-8 | Ruta absoluta liberable con `g_free` o NULL. `resource_path.c` resuelve las carpetas de compilación e instalación. |
| [Transporte](../src/transfer/transfer_platform.h) · `transfer_http` | Prueba curl, wget y wget2 en ese orden solo cuando falta el ejecutable anterior. | WinHTTP y validación de longitud cuando el servidor la declara. | URL y ruta prestadas. Error `G_FILE_ERROR`. El llamador valida el archivo, lo instala y retira los parciales si falla. |
| [Idioma](../src/i18n/i18n_platform.h) · `set_gettext_language` | `g_setenv` y `g_unsetenv` | `_putenv_s` en el entorno de MSVC. Guarda y restaura la variable de locale C que impediría usar el catálogo. | Idioma prestado en el hilo principal. NULL devuelve la selección al sistema. |
| [Temporales](../src/cleanup/cleanup_platform.h) · `cleanup_try_lock`, `cleanup_unlock`, `cleanup_watch`, `cleanup_watch_file` y `cleanup_unwatch` | Descriptor con `flock` y `sigaction` | Archivo con acceso de lectura y escritura exclusivo, rutas UTF-16 e interrupciones del CRT | `CleanupLock` es opaco. NULL indica que no se pudo adquirir. Se retira la vigilancia antes de soltar el bloqueo y sus rutas. |

### Estado, hilos y cierre

- Las preferencias `cfg_*` y el `GKeyFile`, las rutas de modelos, los registros de escritores y backends y las suscripciones de i18n conservan el ámbito de sus módulos. El estado de plataforma se limita al adaptador que lo necesita.
- `ControllerState` conserva la copia del trabajo. `EventDispatch` posee las copias de los textos hasta entregar o descartar el evento. `controller_shutdown` espera al hilo e invalida la sesión antes de destruir el destinatario. Los eventos ya encolados de la sesión anterior no se entregan a la siguiente.
- Cada lote posee un directorio `anatrans-XXXXXX` y un marcador `.anatrans-owner`. El barrido solo actúa sobre directorios de más de una hora cuyo marcador se puede bloquear. Se limita a archivos regulares propios `*_audio.wav` y `transcripcion.tmp`, sin recursión. Los directorios antiguos sin marcador y los lotes activos quedan intactos.
- Se registra `atexit` una sola vez. Se restauran los manejadores previos al acabar. El manejador de interrupción toma el estado con un intercambio atómico, sin reservar memoria, llamar a GLib ni escribir registros. Si una actualización está en curso o un WAV sigue abierto y no admite borrado, el marcador permite recuperarlo en otro lote.
- La incorporación de `cleanup_get_document_path` proporciona una ruta prestada y estable hasta `cleanup_finish` para registrar el provisional antes de escribirlo. `resource_path` conserva su firma y ahora tiene una única definición externa. Los demás cambios en encabezados públicos documentan contratos existentes o corregidos.

## Construcción, dependencias y preprocesador

El [CMake principal](../CMakeLists.txt) fija `ana_platform` con `WIN32` o `CMAKE_SYSTEM_NAME STREQUAL "Linux"`. Selecciona fuentes enumeradas expresamente mediante `target_sources`. Cualquier otro destino da un error de configuración. Se comprobó con el destino de prueba `Generic`. La plataforma del ordenador que compila solo interviene en las herramientas que se ejecutan allí, por ejemplo en [el arranque de vcpkg](../cmake/VcpkgToolchain.cmake). Los presets existentes son nativos. No había un perfil de compilación cruzada en el repositorio y no se certificó ninguno.

| Objetivo | Código común | Implementaciones seleccionadas | Enlace relevante |
|---|---|---|---|
| `ana_download` | Configuración, modelos, descargas, transferencia, ejecución y recursos | `arguments`, `transfer`, `launch`, `resources` | GTK/GLib/GIO vía `PkgConfig::ANA_GTK`. WinHTTP privado en Windows. |
| `ana_core` | Lote, audio, backend, controlador, flujo de transcripción, temporales, traducción y escritores | `cleanup`, `i18n` | `ana_download`, Whisper, libzip, Intl |
| `ana_gui` | GTK y cola visual | `desktop` | `ana_core` y User32 privado en Windows |
| `transcriptor` | `main.c` | `app` | `ana_gui` y la dependencia llama ya declarada |

El proyecto usa C17 sin extensiones. CMake mantiene habilitado C++17 para enlazar las bibliotecas preexistentes de Whisper, GGML y llama. No se añadió código C++ propio. Se mantiene `/utf-8` para MSVC. El registro de vcpkg sigue fijado en `ea1a7396b05637a53bf23c078647ecc0edee4b80`. Entre las versiones comprobadas se encuentran GTK 4.22.4, FFmpeg 9.0, libzip 1.11.4, Whisper 1.8.6 y GGML 0.11.1 con BLAS y Vulkan.

- **Linux.** Procesos GLib y estado POSIX, procfs, `flock`, señales, X11 y bus de sesión por GIO. El transporte HTTP usa herramientas de línea de comandos. Se instala el auxiliar de modelos para Linux. El recurso de yt-dlp es `yt-dlp_linux` y su modo es `0755`.
- **Windows.** API Win32 de procesos, rutas, identificadores y estación de ventanas, el entorno de MSVC y WinHTTP. Se instala FFmpeg con los recursos. El recurso de yt-dlp es `yt-dlp.exe` y se usa `0600` para permitir lectura y escritura mediante el CRT.
- **Datos y capacidades.** Los nombres de ejecutables se derivan de `CMAKE_EXECUTABLE_SUFFIX`. `YTDLP_ASSET`, `ANA_TOOL_MODE`, `ANA_FFMPEG_RESOURCE` y la ruta relativa a los datos instalados proceden de CMake. La disponibilidad de CPU, OpenBLAS, CUDA y Vulkan se comprueba por separado del sistema operativo.
- **QA.** [Los descriptores de pruebas](../qa/tests/CMakeLists.txt) reutilizan las bibliotecas del producto. Las búsquedas por patrón se limitan a descriptores, catálogos, recursos y auditoría. Ninguna incorpora automáticamente fuentes de producción.

### Directivas revisadas

Se eliminaron las condiciones de `__linux__`, `_WIN32` y `G_OS_WIN32`, incluidas las negaciones y la condición conjunta con `ANATRANS_INSTALL_DATA_FROM_BIN`. Se cuentan aperturas de bloque, sin volver a contar `#else` ni `#endif`.

| Archivo inicial | Bloques retirados |
|---|---:|
| `src/main.c` | 5 |
| `src/cleanup.c` | 4 |
| `src/config.c`, `src/download.c`, `src/launch.c` y `src/resource_path.h` | 2 por archivo |
| `src/transfer.c`, `src/i18n.c` y `src/fmt_docx.c` | 1 por archivo |
| `qa/tests/fixtures/fake_ytdlp.c` y `qa/tests/integration/download-install/test.c` | 2 y 1 |

Se mantienen las guardas de encabezados, `VCPKG_FFMPEG_TOOLS_DIR` para el recurso opcional de vcpkg, `I18N_LOCALEDIR` para el directorio de reserva y `GGML_USE_*` / `ANATRANS_HAVE_*` para las prestaciones que exportan las dependencias. En QA, `PO_DIR` e `I18N_LOCALEDIR` verifican la configuración de traducciones y `ANA_EXPECT_BLAS` activa la comprobación BLAS correspondiente. `_POSIX_C_SOURCE` solo está en la implementación Linux que necesita las declaraciones POSIX. La aserción de intercambio de punteros sin bloqueo protege el manejador de señales de ese módulo.

### Utilidades de construcción auditadas

Las herramientas de shell se conservan en el flujo Linux. Windows construye con MSVC, CMake y Ninja nativos. No se añadió un requisito de Bash, WSL o Python para construir la aplicación.

| Archivo | Funciones propias y destino |
|---|---|
| `build.sh` | `usage`, `fail`, `require` y `clean_build` se conservan como utilidades de la construcción Linux. |
| `scripts/check-i18n.sh` | `po_header_value`, `extraer_msgids` y `placeholders` se conservan para validar los catálogos. |
| `scripts/download-ggml-model.sh` | `get_script_path` y `list_models` permanecen en el auxiliar Linux. |
| `qa/lib/runner.sh` | `qa_parse_id`, `qa_parse_category`, `qa_parse_order`, `qa_parse_depends`, `qa_parse_description`, `qa_slug_to_env` y `qa_format_duration` se conservan en el ejecutor de pruebas Linux. |
| `qa/checks/46-menu-registration.check.sh` | `fail` se conserva en la comprobación de integración de escritorio Linux. |
| `qa/tests/CMakeLists.txt` | `ana_add_test` comparte el registro de ejecutables de prueba en ambos destinos. |

También se revisaron `test.sh`, `qa/run.sh`, los siete controles de shell, `scripts/build-mo.sh`, `cmake/BuildCatalog.cmake`, los descriptores de CTest y el manifiesto. Las utilidades anteriores quedan fuera del recuento de definiciones C.

## Correcciones de comportamiento justificadas

| Hallazgo comprobado | Cambio y verificación |
|---|---|
| Al extraer elementos mientras se consultaba la longitud decreciente de la lista, la CLI podía perder parte de una carpeta. | `cli_process` consume la lista ordenada de una sola vez con `g_ptr_array_extend_and_steal`. Una carpeta de cuatro entradas produjo cuatro documentos. |
| Dos rutas con el mismo nombre o una segunda ejecución podían reemplazar un documento. | `publish_transcript` copia desde el provisional privado con `G_FILE_COPY_NONE` y prueba sufijos `_2`, `_3` y sucesivos ante una colisión. Se comprobó el contenido anterior. No se presupone una copia atómica entre sistemas de archivos. |
| El barrido basado únicamente en antigüedad podía afectar a un lote largo de otra instancia. | Se exige propiedad mediante marcador y bloqueo. QA simula una antigüedad de dos horas y comprueba el lote activo, el huérfano recuperable y los directorios ajenos. |
| El estado de espera Linux se interpretaba como un código de salida directo. | Se usa `WEXITSTATUS` o `128 + señal`. Se distingue un proceso terminado con código 23 de un ejecutable ausente. |
| La lectura de la tubería Win32 podía acabar antes de tiempo. La prueba auxiliar también mostró un fallo intermitente en Debug. | Se continúa tras una lectura válida de cero bytes y se drena antes de esperar al hijo, conforme a [ReadFile de Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile). Se comprobaron la escritura y el vaciado de la salida de los auxiliares. Se verificaron por separado 100 repeticiones de `pipe_test` y 100 de `platform_test` tras las correcciones correspondientes. |
| `--auto` en Linux podía requerir un escritorio aun para un lote local. GTK en la estación de servicio de Windows fallaba antes de abrir una ventana. | Linux usa el bus sin iniciar GTK. En Windows el diagnóstico con AddressSanitizer localizó el acceso inválido dentro del código Win32 de GTK al consultar la configuración. Se comprueba la estación antes de inicializar GTK y se devuelve un diagnóstico y código 1 si falta escritorio. Se dejó intacta la dependencia. |
| El controlador podía entregar eventos tras su cierre y omitir URL fallidas del total. | Se invalidan entregas de la sesión cerrada y se contabilizan todos los intentos. El escenario de prueba pasó de tres entregas tardías a cero. Se comprueban éxitos parciales y eventos en el hilo principal. |
| Whisper podía emitir porcentajes superiores a 100 y GTK podía volver a contar el archivo en la fase `listo`. | Se limita el porcentaje a 0–100, se distingue el índice del archivo de la cantidad completada y se corrige el índice de las descargas. |
| En la GUI se contaban duplicados como altas, se reservaba dos veces la lista de filas y había referencias sobrantes a diálogos y resultados sin ruta local. | Se cuentan altas reales, se eliminó la reserva duplicada de 32 bytes detectada en el perfil instrumentado, se liberan las referencias propias de siete diálogos y se comprueban errores y rutas nulas. Se mantuvo el diseño visual. |

## Verificación nativa

Se compiló la copia inicial antes de las extracciones. En Linux se repitieron los siete casos originales en cuatro etapas intermedias y en Windows se comprobó primero la separación con esos mismos siete casos. Los fallos detectados al ampliar las pruebas se corrigieron antes de repetir ambos perfiles. La tabla distingue las omisiones de los éxitos.

| Equipo y configuración | Resultado observado |
|---|---|
| Linux x64, GCC 16.2.1, referencia Release | 7/7 en CTest. `./test.sh` completó sus ocho comprobaciones. |
| Windows 11 x64, MSVC 19.44, referencia Release | 7/7 en CTest nativo |
| Linux Release y Debug, configuración ordinaria | 10/10 en cada perfil. `./test.sh` pasó siete controles y la ejecución de CTest. |
| Linux Release ampliado | 14/14, incluida la ventana GTK en X11 |
| Linux Debug con AddressSanitizer y UndefinedBehaviorSanitizer | 14/14 con las exclusiones de LeakSanitizer detalladas abajo |
| Windows Release ampliado | 13 aprobadas, 1 omitida (`gui_test`), 0 fallos |
| Windows Debug ampliado | 13 aprobadas, 1 omitida (`gui_test`), 0 fallos |
| Linux y Windows Release con `BUILD_TESTING=OFF` | Compilación, instalación y ayuda del ejecutable en ambos. En Linux también se usó una ruta Unicode con espacios para el propio binario. Cada destino compiló 30 fuentes únicas de producto y ninguna de QA. |

### Procedimiento reproducible

En Linux se usaron `./build.sh linux`, `./test.sh` y `./build.sh linux --debug`, además de árboles independientes para las pruebas ampliadas y la instrumentación. En Windows se comprobó `minipc-control --version` (3.1) y se exigió el éxito de `minipc-control sincronizar` antes de cada tanda con cambios. Se trabajó por `ssh minipc` con `call C:\BuildTools\Common7\Tools\VsDevCmd.bat -arch=x64 -host_arch=x64`. Las salidas quedaron separadas de la réplica, bajo `C:\Build\TRANSCRIPTOR_DEFINITIVO` en `Modular-Release` y `Modular-Debug`.

Se usaron los presets `linux`, `linux-debug`, `windows` y `windows-debug` con Ninja. Para cada árbol ampliado se configuraron `ANA_TEST_LOCAL_IPC`, `ANA_TEST_GUI`, `ANA_TEST_AUDIO`, `ANA_TEST_MODEL` y `ANA_TEST_VAD`. La [guía de compilación](COMPILACION.md#verificación-de-esta-revisión) recoge los comandos completos y variables de entrada. Las órdenes básicas son `cmake --preset <perfil> -B <árbol>`, `cmake --build <árbol> --parallel 4`, `ctest --test-dir <árbol> --output-on-failure --no-tests=error -V` y `cmake --install <árbol> --prefix <destino>`.

Se revisó el enlace y se comprobaron los ejecutables instalados fuera de sus directorios de construcción. `architecture_test` lee `compile_commands.json`, detecta fuentes omitidas, duplicadas o del sistema contrario y comprueba los pares, encabezados y dependencias nativas más comunes. Se contrastaron símbolos con `nm` en Linux y dependencias con `dumpbin /dependents` en Windows. No se observaron definiciones múltiples, referencias sin resolver ni inclusión de archivos C. El control complementa la revisión humana de dependencias indirectas.

### Cobertura y pruebas adicionales

| Área | Casos ejercitados |
|---|---|
| CLI y escritorio | Ayuda, backend inválido, modelo ausente, lotes sin pantalla y `--auto`. En Linux, el ejecutable real entregó dos rutas en orden a una `GApplication` de prueba sobre un bus privado y se verificó el recorrido sin receptor. En Windows se comprobó el lote local. |
| GTK | En Linux se abrió una ventana real en perfil temporal, se enviaron entradas válidas, duplicadas y ajenas a los formatos aceptados, se cambió el idioma y se cerró la ventana. En Windows se comprobó el diagnóstico sin escritorio y CTest recibió el código de omisión 77 del auxiliar. |
| Voz y cola | Whisper small y Silero locales, modelo personalizado y modo sencillo, procesamiento individual y carpeta de cuatro archivos. El controlador rechazó un segundo arranque concurrente. Un lote con dos WAV válidos y uno dañado entre ellos completó dos de tres, con una sola carga de modelo, progreso y tres informes en el hilo principal. En los dos sistemas, la ausencia de Silero permitió continuar sin VAD. |
| Instalación, vídeo y formatos | Los ejecutables instalados procesaron MP4 con audio real y rutas con espacios, ñ y caracteres japoneses. Se verificaron TXT, Markdown, LaTeX, XML dentro del DOCX y texto extraído del PDF. Un FFmpeg inexistente produjo error controlado sin añadir documentos. |
| Colisiones entre procesos | Dos instancias Linux con directorios temporales solapados procesaron dos entradas homónimas en un mismo destino. El texto preexistente permaneció intacto y se generaron `_2` y `_3`. El barrido conservó enlaces, subcarpetas, archivos ajenos y directorios sin marcador. |
| Hardware | `--list-backends`, selección de CPU y Vulkan, comprobación de multiplicación con BLAS y rechazo de CUDA no compilado. Se observó inferencia Vulkan en Radeon RX 5600 XT de Linux e Intel UHD de Windows. El MP4 se transcribió solicitando OpenBLAS en Linux y Vulkan en Windows. |
| Descargas | Instalación desde recursos de prueba, reutilización y rechazo de suma incorrecta. Un servidor efímero en `127.0.0.1` permitió contrastar éxito, HTTP 404 y respuesta truncada con curl y WinHTTP. El mismo caso pasó en Linux con solo wget disponible. Las pruebas de yt-dlp emplearon un ejecutable auxiliar controlado. |
| Procesos y cierre | Argumentos Unicode, comillas, barras, argumento vacío, selección de salida o error, código de salida, herramienta ausente, salida normal, `atexit`, `SIGINT` y `SIGTERM` generadas en hijos de prueba. En Windows se probaron escrituras vacías intercaladas con 128 KiB de datos. En Linux se repitieron 20 veces cada una de las pruebas de CLI, plataforma y controlador, con 60 éxitos. |
| Traducciones | Se verificaron los catálogos y la disposición de 97 mensajes en ocho idiomas. `i18n_layout` informó 44 avisos y cero errores. |

### Tiempos observados en el mismo lote sin Silero

Se usaron las instalaciones Release sin QA, Whisper small, idioma inglés, TXT, dos copias del mismo WAV mono de 5,97 segundos y `OPENBLAS_NUM_THREADS=1`. Ambas rutas produjeron dos documentos con texto y mantuvieron intacto un tercero preexistente. En la carpeta de Windows, sin distinción de mayúsculas, se contrastaron `Voz.wav`, `voz.wav` y `vOz_transcripcion.txt`. En Linux se usaron dos nombres idénticos en carpetas diferentes. Las dos ejecuciones de cada equipo conservaron el original y generaron los sufijos `_2` y `_3`.

| Equipo | CPU solicitada | Vulkan solicitado |
|---|---:|---:|
| Linux con Radeon RX 5600 XT | 7,1 s | 1,2 s |
| Mini PC Windows con Intel UHD | 276,8 s | 8,8 s |

Son tiempos aproximados de **un lote de dos archivos por modo**. En Linux se midió el proceso completo con un reloj monotónico. En Windows se usaron las horas de creación del archivo protegido, escrito inmediatamente antes de invocar la CLI, y de la última salida. En estos equipos Vulkan terminó antes. Las máquinas, los controladores y las condiciones de medición son distintos. No se puede atribuir la diferencia entre equipos al sistema operativo ni determinar una regresión de rendimiento con esta muestra.

### Memoria, advertencias y límites de la evidencia

- Se compararon configuraciones de la referencia y de la versión migrada. Sin filtros, LeakSanitizer informó de asignaciones de Fontconfig en `i18n_layout` y `portability_test` en ambas, y de Mesa/EGL al abrir GTK. Tras corregir la reserva propia duplicada se repitió la batería con exclusiones limitadas a `FcPatternObjectInsertElt`, `FcCharSetFindLeafCreate`, `FcCharSetPutLeaf` y `libEGL_mesa.so`. No apareció otro fallo en esa ejecución. Las exclusiones y el alcance de las pruebas impiden garantizar ausencia de fugas en todo el programa.
- La comprobación adicional en GCC utilizó `-Wall -Wextra -Wpedantic -Wshadow -Wformat=2 -Werror=implicit-function-declaration`. El recuento inicial y final coincidió en 28 parámetros sin usar, cuatro avisos pedánticos de callbacks y 12 de formatos no literales asociados a traducciones. No se detectaron declaraciones implícitas ni nuevas categorías de advertencias. La instrumentación de Windows se utilizó para diagnosticar el inicio de GTK. No se ejecutó allí una batería completa de análisis de fugas.
- En la prueba adicional de producción se reutilizaron los paquetes ya instalados con `VCPKG_MANIFEST_INSTALL=OFF`. CMake avisó en ambos sistemas que en ese caso no se consume la opción de arranque `VCPKG_BOOTSTRAP_OPTIONS` del preset. No es una advertencia del compilador de C.
- Las cifras de [la revisión de portabilidad anterior](PORTABILIDAD.md) se mantienen separadas de las mediciones de esta migración.

## Pendientes y alcance funcional

1. **Escritorio interactivo de Windows.** Repetir `gui_test` en una consola del escritorio, con `ctest --test-dir <árbol> -R "^gui_test$" -V`. La apertura visual, los selectores y la interacción humana completa siguen pendientes. La entrega Linux al receptor controlado y el manejo de entradas por GTK se probaron por separado. No se realizó una sesión manual de principio a fin desde el menú real.
2. **Red y dispositivos.** No se ejecutó una descarga simultánea de tres modelos desde la GUI, una descarga pública en vivo de yt-dlp ni el recorrido de wget2, ausente en el equipo. CUDA no está compilado y el proyecto no ofrece HIP. La elección CPU/OpenBLAS no prueba aislamiento interno de BLAS dentro de Whisper.
3. **Interrupciones.** Las señales se generaron en procesos de prueba. Quedan fuera el gesto físico Ctrl+C en una consola de Windows, el cierre forzado sin manejador y la terminación de todo un árbol de procesos externos. El cierre normal espera al trabajador.
4. **Funciones que no existían al iniciar.** No había pausa y reanudación del lote, cancelación de una transcripción activa, reintentos automáticos de la aplicación, cálculo propio de tiempo restante ni apagado del equipo. El cambio de herramienta HTTP ante ausencia y la estimación que muestra yt-dlp son comportamientos distintos. No se añadieron controles nuevos ni se solicitó un apagado real o simulado.

## Cómo extender la arquitectura

**Función nueva.** Comenzar por el módulo común y comprobar C estándar, GLib/GIO y las APIs ya disponibles. Si la tarea es portable, implementar y probar una vez. Si varía solo una operación, declarar el contrato en `<módulo>_platform.h`, definir errores, propiedad y reglas de hilos y compilar los dos archivos nativos contra él. Registrar fuentes explícitas en el objetivo correspondiente y enlazar las pruebas con la misma biblioteca. Mantener `static` para los auxiliares de una sola unidad.

**Plataforma nueva.** Añadir una rama de destino en CMake, declarar sus bibliotecas, sufijos, permisos, instalación y herramientas, y proveer las ocho implementaciones que cubren las 12 operaciones. Mantener intactos los consumidores. Revisar presets, triplets, condiciones de QA y la lista de sistemas que valida [el control de arquitectura](../qa/tests/architecture/check.cmake). Verificar en una máquina nativa compilación, símbolos, instalación, CLI, escritorio, rutas Unicode, procesos, temporales y transcripción real. Actualizar los inventarios y documentar las diferencias de comportamiento explícitas. Véase la [guía de desarrollo](GUIA_DE_DESARROLLO.md#añadir-una-operación-o-un-sistema).

## Relación de archivos de esta migración

Comparación por contenido con la copia local inicial. Se trasladaron responsabilidades y definiciones entre archivos. Se crearon 43 archivos y se modificaron 41. No se trasladó ni eliminó ningún archivo completo. Se enumeran también los archivos que ya estaban sin seguimiento y fueron modificados.

**Creados (43)**

- `docs/` — `INVENTARIO_ACTUAL.csv`, `INVENTARIO_ORIGINAL.csv`, `MIGRACION_MULTIPLATAFORMA.md`.
- `qa/tests/architecture/` — `check.cmake`, `test.cmake`.
- `qa/tests/integration/cli/` — `test.c`, `test.cmake`.
- `qa/tests/integration/desktop/` — `test.cmake`, `test_linux.c`.
- `qa/tests/integration/gui/` — `test.c`, `test.cmake`.
- `qa/tests/integration/http/` — `test.c`, `test.cmake`.
- `qa/tests/integration/platform/` — `pipe_windows.c`, `test.c`, `test.cmake`.
- `qa/tests/integration/transcription/` — `test.c`, `test.cmake`.
- `src/app/` — `app_linux.c`, `app_platform.h`, `app_windows.c`, `arguments_linux.c`, `arguments_platform.h`, `arguments_windows.c`, `desktop_linux.c`, `desktop_platform.h`, `desktop_windows.c`.
- `src/cleanup/` — `cleanup_linux.c`, `cleanup_platform.h`, `cleanup_windows.c`.
- `src/i18n/` — `i18n_linux.c`, `i18n_platform.h`, `i18n_windows.c`.
- `src/launch/` — `launch_linux.c`, `launch_platform.h`, `launch_windows.c`.
- `src/` — `resource_path.c`.
- `src/resources/` — `resources_linux.c`, `resources_platform.h`, `resources_windows.c`.
- `src/transfer/` — `transfer_linux.c`, `transfer_platform.h`, `transfer_windows.c`.

**Modificados (41)**

- Raíz — `AGENTS.md`, `CMakeLists.txt`, `README.es.md`, `README.md`.
- `docs/` — `ARQUITECTURA.md`, `COMPILACION.md`, `DEPENDENCIAS.md`, `GUIA_DE_DESARROLLO.md`, `INVENTARIO_FUNCIONES.md`, `PORTABILIDAD.md`.
- `qa/` — `README.md`.
- `qa/tests/` — `CMakeLists.txt`.
- `qa/tests/fixtures/` — `fake_ytdlp.c`.
- `qa/tests/integration/backend/` — `test.c`, `test.cmake`.
- `qa/tests/integration/controller-download/` — `test.c`, `test.cmake`.
- `qa/tests/integration/download-install/` — `test.c`, `test.cmake`.
- `qa/tests/integration/i18n-catalogs/` — `test.cmake`.
- `qa/tests/integration/i18n-layout/` — `test.cmake`.
- `qa/tests/integration/portability/` — `test.cmake`.
- `src/` — `cleanup.c`, `cleanup.h`, `config.c`, `controller.c`, `controller.h`, `download.c`, `fmt_docx.c`, `gui.c`, `i18n.c`, `launch.c`, `launch.h`, `main.c`, `models.c`, `process.c`, `process.h`, `resource_path.h`, `transcribe.c`, `transfer.c`, `transfer.h`.
