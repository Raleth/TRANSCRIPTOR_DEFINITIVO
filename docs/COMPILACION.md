# Compilar Ana-Trans desde cero

Linux x64 con glibc y Windows x64 con MSVC usan presets nativos de Ninja de configuración única.
Ejecuta los comandos desde la raíz del proyecto, un perfil a la vez. Release
es la compilación optimizada y Debug genera símbolos para depurar.

**Windows 11 x64 es experimental y puede ser inestable.** Se compiló y se
transcribió voz real con MSVC en ambos perfiles. Sigue pendiente comprobar
la ventana desde el escritorio de Windows. Consulta los
[resultados por plataforma](#verificación-de-esta-revisión).

Para una copia local sigue las instrucciones de [Linux](#linux-x64) o
[Windows](#windows-x64). Si usas la réplica del mini PC, ve directamente al
[procedimiento con directorios externos](#mini-pc-con-windows).

## Limpieza automática de vcpkg

Los cuatro presets de [CMakePresets.json](../CMakePresets.json) heredan
`VCPKG_INSTALL_OPTIONS` del preset `base`. Al configurar con un preset, vcpkg
aplica estas opciones a cada dependencia que compila correctamente.

- `--clean-buildtrees-after-build` retira los subdirectorios de trabajo del
  paquete en `buildtrees/` y conserva los registros de compilación.
- `--clean-packages-after-build` elimina la copia temporal del paquete en
  `packages/` una vez instalado.

La limpieza conserva `vcpkg_installed/`, las descargas, la caché binaria y
los ejecutables Debug y Release. No recorre los directorios de pruebas ni
borra residuos de compilaciones anteriores. Si todas las dependencias ya
están instaladas, es normal que el espacio ocupado apenas cambie.

Para conservar los archivos intermedios durante un diagnóstico, ejecuta
`cmake --preset linux -DVCPKG_INSTALL_OPTIONS=`. Sustituye `linux` por
`linux-debug`, `windows` o `windows-debug` según el perfil. La siguiente
configuración con el preset sin esa opción reactiva la limpieza.
Puedes verificar las dos opciones en la entrada `VCPKG_INSTALL_OPTIONS`
del archivo `CMakeCache.txt` del perfil.

## Linux x64

Instala Git, CMake 3.25 o posterior, Ninja, Bash, GCC/G++ o Clang con soporte
C17 y C++17, y las herramientas de los ports de vcpkg. La compilación de GTK
requiere las bibliotecas de desarrollo de X11, OpenGL/EGL y DRM del sistema.
Para ejecutar la GUI necesitas una sesión X11 o XWayland. Las pruebas de
traducción necesitan al menos un locale regional UTF-8, como `en_US.UTF-8`.
Las pruebas de menú e instancia única necesitan `dbus-daemon` y
`dbus-run-session` para crear un bus D-Bus privado.

Ejemplo de paquetes para Debian y Ubuntu. Comprueba la versión de CMake
disponible en tu distribución.

```sh
sudo apt install build-essential cmake ninja-build git curl ca-certificates \
  tar zip unzip pkg-config python3 autoconf automake libtool bison flex nasm \
  gettext locales dbus libdrm-dev libgl-dev libegl-dev libgles-dev \
  libx11-dev libxcb1-dev libxext-dev libxrender-dev libxft-dev libxi-dev libxrandr-dev \
  libxcursor-dev libxdamage-dev libxfixes-dev libxinerama-dev
sudo locale-gen en_US.UTF-8
```

Prepara vcpkg una sola vez. Omite este paso si ya tienes la revisión indicada.

```sh
git clone https://github.com/microsoft/vcpkg.git vcpkg
git -C vcpkg checkout --detach ea1a7396b05637a53bf23c078647ecc0edee4b80
```

La revisión indicada incluye la base del registro declarada en
`vcpkg-configuration.json`. CMake inicializa el ejecutable de vcpkg en la
primera ejecución y restaura los binarios de su caché si están disponibles.
Si faltan, vcpkg descarga y compila los ports del manifiesto. El primer
arranque necesita red, espacio en disco y puede tardar varios minutos.

Puedes invocar el script desde otro directorio, por ejemplo
`"/ruta/al/proyecto/build.sh" linux`. Para usar un clon externo, define
`VCPKG_ROOT` con su ruta absoluta antes de la primera configuración. El clon
debe tener historial suficiente para resolver la revisión fijada. En CMake,
`-DVCPKG_ROOT=/ruta/al/clon` tiene prioridad sobre la variable de entorno.

En el equipo Linux de pruebas se usó un clon externo al directorio `vcpkg/`.
Solo si ya tienes ese clon, selecciona su ruta en la misma terminal.

```sh
export VCPKG_ROOT="$PWD/build/portable-verification/pinned-vcpkg"
git -C "$VCPKG_ROOT" rev-parse HEAD
```

Con vcpkg preparado, compila y comprueba los dos perfiles.

```sh
./build.sh linux
./build/linux/transcriptor --list-backends
./test.sh
./build.sh linux --debug
./build/linux-debug/transcriptor --list-backends
```

| Tarea | Comando |
|---|---|
| Compilar Release y probar | `./build.sh linux` |
| Compilar Debug y probar | `./build.sh linux --debug` |
| Compilar solo la aplicación | `./build.sh linux --no-test` |
| Recrear Release | `./build.sh linux --clean` |
| Borrar Debug | `./build.sh clean linux --debug` |
| Ejecutar toda la validación del repositorio | `./test.sh` |

Los ejecutables quedan en `build/linux/transcriptor` y
`build/linux-debug/transcriptor`. La compilación es incremental por defecto.
`clean` y `--clean` actúan sobre el directorio del preset. Las dependencias de
ambos perfiles se conservan en `vcpkg_installed/`.

### Usar CMake directamente

Como alternativa al script, ejecuta el bloque del perfil que necesites.

```sh
cmake --preset linux
cmake --build --preset linux --parallel 4
ctest --preset linux

cmake --preset linux-debug
cmake --build --preset linux-debug --parallel 4
ctest --preset linux-debug
```

Para configurar
desde otro directorio, pasa la raíz con `cmake -S "/ruta/al/proyecto" --preset linux`
y usa `cmake --build "/ruta/al/proyecto/build/linux"` y
`ctest --test-dir "/ruta/al/proyecto/build/linux" --output-on-failure`.
Para elegir un compilador distinto, define `CC` y `CXX` antes de configurar un
directorio nuevo o usa `cmake --preset linux --fresh` al cambiarlo.

### Instalación local en Linux

```sh
cmake --install build/linux --prefix "$HOME/.local"
"$HOME/.local/bin/transcriptor" --list-backends
```

Puedes elegir otro prefijo. El script de modelos y los catálogos se instalan
en `share/transcriptor` y se buscan en relación con el ejecutable. El binario
instalado sigue usando las bibliotecas y el ffmpeg del árbol
`vcpkg_installed/` de la compilación. Conserva ese árbol para una instalación
local. Vulkan requiere además un driver usable en el equipo. La descarga de
modelos en ejecución usa `curl`, `wget` o `wget2`. El instalador de
yt-dlp gestiona el binario Linux x64 al solicitar una descarga por URL.

## Windows x64

Instala Git para Windows, CMake 3.25 o posterior, Ninja y Visual Studio 2022
Build Tools con **Desarrollo para el escritorio con C++**, MSVC x64 y un
Windows SDK. Usa **x64 Native Tools Command Prompt for VS 2022** para que
CMake encuentre el compilador y el SDK. Este flujo usa CMD y funciona sin
Git Bash ni WSL. En una copia local nueva prepara vcpkg una sola vez.

```bat
git clone https://github.com/microsoft/vcpkg.git vcpkg
git -C vcpkg checkout --detach ea1a7396b05637a53bf23c078647ecc0edee4b80
```

Si la consola de Visual Studio define `VCPKG_ROOT` para otro clon, selecciona
el del proyecto con `set "VCPKG_ROOT=%CD%\vcpkg"` antes de configurar.
La primera configuración inicializa vcpkg y prepara las dependencias.

### Release y Debug en una copia local

```bat
cmake --preset windows
cmake --build --preset windows --parallel 4
ctest --preset windows
build\windows\transcriptor.exe --list-backends

cmake --preset windows-debug
cmake --build --preset windows-debug --parallel 4
ctest --preset windows-debug
build\windows-debug\transcriptor.exe --list-backends
```

Para limpiar los objetos de Release usa `cmake --build --preset windows --target clean`.
Para recrear la configuración usa `cmake --preset windows --fresh`.
En Debug usa `windows-debug` en ambos casos.

### Instalación local en Windows

```bat
cmake --install build\windows --prefix "%LOCALAPPDATA%\Programs\Ana-Trans"
"%LOCALAPPDATA%\Programs\Ana-Trans\bin\transcriptor.exe" --list-backends
```

La instalación incluye las DLL, los catálogos y FFmpeg. Conserva la estructura
del directorio instalado. Los modelos y yt-dlp se descargan con WinHTTP.
Para abrir la ventana, ejecuta `transcriptor.exe` sin argumentos en una sesión
gráfica. Consulta los [ejemplos de archivos, carpetas y URL](../README.es.md#uso).

## Verificación de esta revisión

Resultados de la última validación ampliada con la selección de carpetas.

| Sistema | Release | Debug |
|---|---|---|
| Linux x64 · GCC 16.2.1 | 14 aprobadas, incluida GTK en X11 | 14 aprobadas con ASan y UBSan |
| Windows 11 x64 · MSVC 19.44 | 13 aprobadas, 1 omitida, 0 fallos | 13 aprobadas, 1 omitida, 0 fallos |

En Windows se omitió `gui_test` por falta de escritorio en SSH. La prueba
de transcripción real sí pasó en ambos perfiles. En Linux la batería estándar
pasó 10 de 10 en cada perfil y `./test.sh` completó sus ocho comprobaciones.
El [informe de migración](MIGRACION_MULTIPLATAFORMA.md#verificación-nativa)
detalla la instrumentación de Debug, las exclusiones de LeakSanitizer y los
límites de las pruebas. La [matriz histórica](PORTABILIDAD.md) corresponde
a la etapa anterior.

### Pruebas ampliadas

El paquete estándar con los presets de Ninja registra 10 pruebas en Linux
y 11 en Windows. Las opciones siguientes permiten añadir verificaciones en
un árbol de compilación independiente. Se pueden utilizar por separado.

| Opción de configuración | Requisito y efecto |
|---|---|
| `-DANA_TEST_LOCAL_IPC=ON` | Habilita un servidor efímero en 127.0.0.1 y, en Linux, un bus de sesión privado con `dbus-daemon` |
| `-DANA_TEST_GUI=ON` | Abre y cierra una ventana con perfil temporal. Sin escritorio comprueba el diagnóstico y marca la parte gráfica omitida |
| `-DANA_TEST_AUDIO=...` y `-DANA_TEST_MODEL=...` | Activa el lote de voz real. Usa rutas absolutas a un WAV corto con voz y un modelo Whisper local |
| `-DANA_TEST_VAD=...` | Añade Silero local a la prueba de voz. Si se omite, se prueba el recorrido sin VAD |

Los archivos de prueba son locales y no se distribuyen con el repositorio.
Ajusta las rutas de `AUDIO`, `MODELO` y `VAD` a los archivos disponibles.
Con `-B` se cambia la carpeta del preset. En ese caso usa la misma ruta en
`cmake --build` y `ctest --test-dir`. Los comandos `--build --preset` y
`ctest --preset` apuntan a las carpetas predeterminadas.

En Linux, este ejemplo activa la batería ampliada en Release. Para Debug
cambia `linux` por `linux-debug` y `build/linux-qa` por `build/linux-debug-qa`
en todo el bloque. Los sanitizadores se habilitan por separado.

```sh
AUDIO="$PWD/build/pruebas-portabilidad/speech.wav"
MODELO="$PWD/build/pruebas-portabilidad/datos/models/ggml-small.bin"
VAD="$PWD/build/pruebas-portabilidad/datos/models/silero-v5.1.2-ggml.bin"
cmake --preset linux -B build/linux-qa \
  -DANA_TEST_LOCAL_IPC=ON -DANA_TEST_GUI=ON \
  "-DANA_TEST_AUDIO=$AUDIO" "-DANA_TEST_MODEL=$MODELO" "-DANA_TEST_VAD=$VAD"
cmake --build build/linux-qa --parallel 4
ctest --test-dir build/linux-qa --output-on-failure --no-tests=error -V
```

## Mini PC con Windows

Sigue el manual central de Proyectos. Guarda los cambios en Linux y mantén
los fuentes sin cambios durante la tanda. Desde Linux, comprueba la versión
de `minipc-control` y confirma la sincronización antes de entrar en Windows.

```sh
minipc-control --version && minipc-control sincronizar && ssh minipc
```

Si falla la sincronización, resuélvela antes de compilar. La réplica recibe
los fuentes desde Linux.

### Compilar desde una consola normal

En Windows abre la carpeta `TRANSCRIPTOR_DEFINITIVO` en el Explorador y
elige **Abrir en Terminal**. En CMD o PowerShell ejecuta uno de estos comandos.

| Perfil | Comando | Ejecutable |
|---|---|---|
| Release | `.\compilar-minipc.cmd` | `C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Release\transcriptor.exe` |
| Debug | `.\compilar-minipc.cmd debug` | `C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Debug\transcriptor.exe` |

El [script del mini PC](../compilar-minipc.cmd) carga MSVC, CMake, Ninja y
CTest para esa ejecución. Usa el clon local de vcpkg, compila y ejecuta las
pruebas configuradas en el directorio de cada perfil. Si el directorio ya
tiene habilitadas las pruebas ampliadas, conserva sus opciones. El script
deja intacta la configuración global de Windows.

### Usar CMake directamente en CMD

Si Windows dice que `cmake` no se reconoce, abre **Símbolo del sistema**
o escribe `cmd.exe` en PowerShell. Ejecuta el siguiente bloque en la misma
ventana en la que vas a compilar. Repite la inicialización en cada nueva
sesión. Comprueba que la revisión de vcpkg coincida con la indicada en
[Windows x64](#windows-x64).

```bat
call C:\BuildTools\Common7\Tools\VsDevCmd.bat -arch=x64 -host_arch=x64
where cmake
cmake --version
cd /d "%USERPROFILE%\Desktop\proyectos\TRANSCRIPTOR_DEFINITIVO"
set "VCPKG_ROOT=%CD%\vcpkg"
git -C "%VCPKG_ROOT%" rev-parse HEAD
```

### Compilación y pruebas ampliadas en CMD

Usa la misma consola. En otra máquina Windows puedes empezar aquí desde
una consola de desarrollo x64 en la raíz del proyecto, con vcpkg preparado.
Adapta las rutas a los recursos locales y elige una carpeta de compilación
fuera de la réplica. Estas son las rutas empleadas en el mini PC.

```bat
set "AUDIO=%CD%\build\pruebas-portabilidad\speech.wav"
set "MODELO=%CD%\build\pruebas-portabilidad\datos\models\ggml-small.bin"
set "VAD=%CD%\build\pruebas-portabilidad\datos\models\silero-v5.1.2-ggml.bin"
set "REL=C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Release"
set "DBG=C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Debug"
```

**Release**

```bat
cmake --preset windows -B "%REL%" ^
  -DANA_TEST_LOCAL_IPC=ON -DANA_TEST_GUI=ON ^
  "-DANA_TEST_AUDIO=%AUDIO%" "-DANA_TEST_MODEL=%MODELO%" "-DANA_TEST_VAD=%VAD%"
cmake --build "%REL%" --parallel 4
ctest --test-dir "%REL%" --output-on-failure --no-tests=error -V
"%REL%\transcriptor.exe" --list-backends
```

**Debug**

```bat
cmake --preset windows-debug -B "%DBG%" ^
  -DANA_TEST_LOCAL_IPC=ON -DANA_TEST_GUI=ON ^
  "-DANA_TEST_AUDIO=%AUDIO%" "-DANA_TEST_MODEL=%MODELO%" "-DANA_TEST_VAD=%VAD%"
cmake --build "%DBG%" --parallel 4
ctest --test-dir "%DBG%" --output-on-failure --no-tests=error -V
"%DBG%\transcriptor.exe" --list-backends
```

### Comprobar la ventana de Windows

Revisa las omisiones de CTest aunque el resumen indique cero fallos.
Por SSH sin escritorio, `gui_test` comprueba el diagnóstico y queda omitida.
Para repetirla, abre CMD **desde el escritorio de Windows** y ejecuta
estas órdenes sobre los directorios ya compilados.

```bat
call C:\BuildTools\Common7\Tools\VsDevCmd.bat -arch=x64 -host_arch=x64
ctest --test-dir "C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Release" -R "^gui_test$" --no-tests=error -V
ctest --test-dir "C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Debug" -R "^gui_test$" --no-tests=error -V
```

La prueba abre y cierra la ventana. Para comprobar manualmente el selector,
abre `transcriptor.exe` sin argumentos y confirma una carpeta con
**Transcribir carpeta**. Los archivos compatibles del primer nivel deben procesarse de
inmediato. Los archivos y las URL añadidos a la cola manual deben esperar a
**Procesar**.

## Errores frecuentes

| Mensaje o síntoma | Qué revisar |
|---|---|
| Windows no reconoce `cmake`, `ctest` o `ninja` | En el [mini PC](#mini-pc-con-windows), usa `.\compilar-minipc.cmd` o carga `VsDevCmd.bat` en la misma consola CMD. |
| Toolchain de vcpkg ausente | Clona vcpkg en `vcpkg/` o corrige `VCPKG_ROOT`. Si heredaste una ruta obsoleta, elimina esa variable del entorno para usar el clon local. |
| Cambió el toolchain, el compilador o la ubicación del proyecto | Configura con `cmake --preset linux --fresh` o `./build.sh linux --clean`. Usa el preset correspondiente en Windows. |
| Falló vcpkg | Revisa `build/<preset>/vcpkg-manifest-install.log` y los logs bajo `vcpkg/buildtrees/<port>/`. Si falla la inicialización, revisa `vcpkg-bootstrap.log`. |
| El registro no encuentra la revisión base | Usa un clon completo de vcpkg y ejecuta el checkout indicado arriba. |
| Compilación interrumpida por falta de memoria | Baja el paralelismo de las dependencias con `VCPKG_MAX_CONCURRENCY=4` antes de volver a compilar. |
| Falta un módulo X11 o `libdrm` en Linux | Instala los paquetes de desarrollo del sistema y vuelve a configurar. |
| Fallan las pruebas de traducción con locale C | Comprueba los locales con `locale -a` y genera un locale regional UTF-8. |
| No aparece Vulkan con `--list-backends` | Comprueba que el driver Vulkan esté instalado y que el proceso tenga acceso al dispositivo. CPU y OpenBLAS están disponibles sin GPU. |
