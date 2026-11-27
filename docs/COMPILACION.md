# Compilar Ana-Trans desde cero

Linux x64 con glibc es la plataforma de referencia. Windows x64 tiene presets
experimentales para MSVC y requiere verificación nativa. Los presets son
nativos y usan Ninja de configuración única.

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

En una copia del proyecto, prepara vcpkg y ejecuta el script.

```sh
git clone https://github.com/microsoft/vcpkg.git vcpkg
git -C vcpkg checkout --detach ea1a7396b05637a53bf23c078647ecc0edee4b80
./build.sh linux
./build/linux/transcriptor --list-backends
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

Desde la raíz, el flujo equivalente usa estos tres comandos.

```sh
cmake --preset linux
cmake --build --preset linux
ctest --preset linux
```

Usa `linux-debug` en los tres comandos para seleccionar Debug. Para configurar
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
modelos en ejecución usa `sh` y `curl`, `wget` o `wget2`. El instalador de
yt-dlp gestiona el binario Linux x64 al solicitar una descarga por URL.

## Windows x64 experimental

Instala Git para Windows, CMake 3.25 o posterior, Ninja y Visual Studio 2022
Build Tools con **Desarrollo para el escritorio con C++**, MSVC x64 y un
Windows SDK. Usa **x64 Native Tools Command Prompt for VS 2022** para que
CMake encuentre el compilador y el SDK. Ejecuta estos comandos desde la raíz.

```bat
git clone https://github.com/microsoft/vcpkg.git vcpkg
git -C vcpkg checkout --detach ea1a7396b05637a53bf23c078647ecc0edee4b80
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
build\windows\transcriptor.exe --list-backends
```

Usa `windows-debug` para Debug. Si usas Git Bash con el entorno x64 de MSVC
ya cargado, también está disponible `./build.sh windows`. En el flujo nativo
de CMake puedes limpiar con `cmake --build --preset windows --target clean`
o recrear la configuración con `cmake --preset windows --fresh`. Queda
pendiente verificar el enlace y la ejecución nativos, la GUI, los catálogos y
las descargas. Las pruebas de descarga basadas en fixtures de shell se
ejecutan en Linux.

## Verificación de esta revisión

En Manjaro Linux x64, con GCC 16 y CMake 4.5, se configuró la aplicación
desde una copia separada. vcpkg compiló los 71 paquetes de la revisión
fijada desde las fuentes, con archivos de descarga ya disponibles y una
caché binaria vacía. La verificación sobre la rama que incluye la bandeja
pasó los nueve controles de QA y CTest terminó sin fallos en Release y Debug.
Se ejecutaron diez casos por perfil y el caso de bandeja se omitió por falta
de un modelo Whisper real en el entorno aislado.

También se verificaron la compilación incremental desde otro directorio
con una ruta con espacios y la instalación local con un prefijo alternativo.
La prueba nativa de Windows x64 y la aceleración Vulkan con GPU quedan
pendientes.

## Errores frecuentes

| Mensaje o síntoma | Qué revisar |
|---|---|
| Toolchain de vcpkg ausente | Clona vcpkg en `vcpkg/` o corrige `VCPKG_ROOT`. Si heredaste una ruta obsoleta, elimina esa variable del entorno para usar el clon local. |
| Cambió el toolchain, el compilador o la ubicación del proyecto | Configura con `cmake --preset linux --fresh` o `./build.sh linux --clean`. Usa el preset correspondiente en Windows. |
| Falló vcpkg | Revisa `build/<preset>/vcpkg-manifest-install.log` y los logs bajo `vcpkg/buildtrees/<port>/`. Si falla la inicialización, revisa `vcpkg-bootstrap.log`. |
| El registro no encuentra la revisión base | Usa un clon completo de vcpkg y ejecuta el checkout indicado arriba. |
| Compilación interrumpida por falta de memoria | Baja el paralelismo de las dependencias con `VCPKG_MAX_CONCURRENCY=4` antes de volver a compilar. |
| Falta un módulo X11 o `libdrm` en Linux | Instala los paquetes de desarrollo del sistema y vuelve a configurar. |
| Fallan las pruebas de traducción con locale C | Comprueba los locales con `locale -a` y genera un locale regional UTF-8. |
| No aparece Vulkan con `--list-backends` | Comprueba que el driver Vulkan esté instalado y que el proceso tenga acceso al dispositivo. CPU y OpenBLAS están disponibles sin GPU. |
