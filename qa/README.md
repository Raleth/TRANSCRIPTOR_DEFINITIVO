# QA — Sistema unificado de verificación

## Linux x64

Desde la raíz del proyecto, usa Bash para ejecutar los controles del
repositorio y CTest.

```sh
./test.sh                # todo
./test.sh --list         # qué se ejecutará
./test.sh --group validation
./test.sh --check validation-i18n --verbose
./test.sh --test backend_test
```

## Windows x64

Tras [compilar con MSVC](../docs/COMPILACION.md#windows-x64), ejecuta CTest
en CMD desde la raíz de una copia local. Elige el perfil compilado.

```bat
ctest --preset windows
ctest --preset windows-debug
```

En el [mini PC](../docs/COMPILACION.md#mini-pc-con-windows) usa
`ctest --test-dir` con la ruta externa de cada compilación. En la última
tanda por SSH, `gui_test` quedó omitida en ambos perfiles. Para incluirla,
[repite la prueba desde el escritorio](../docs/COMPILACION.md#comprobar-la-ventana-de-windows).

## Estructura

```
test.sh                 # wrapper -> qa/run.sh
qa/
├── run.sh              # runner extensible (descubre checks + ctest)
├── lib/runner.sh       # utilidades
├── checks/
│   ├── 10-validation-shell-syntax.check.sh
│   ├── 15-validation-whitespace.check.sh
│   ├── 20-validation-i18n.check.sh
│   ├── 30-build-configure.check.sh
│   ├── 40-build-compile.check.sh
│   ├── 45-build-vulkan-loader.check.sh
│   └── 46-menu-registration.check.sh
└── tests/
    ├── CMakeLists.txt  # descubre test.cmake automáticamente
    ├── architecture/   # valida fuentes, contratos y selección en compile_commands.json
    ├── fixtures/       # auxiliar de yt-dlp para pruebas locales
    └── integration/
        ├── backend/ · cli/ · controller-download/
        ├── download/ · download-install/
        ├── i18n-catalogs/ · i18n-layout/
        ├── platform/ · portability/
        └── desktop/ · gui/ · http/ · transcription/  # opcionales
```

Las pruebas de descargas usan un ejecutable C de prueba en `qa/tests/fixtures`. `portability_test` comprueba preferencias, rutas Unicode y los cinco formatos sin necesitar red.

`platform_test` comprueba argumentos, salida, estado del hijo, bloqueos,
señales y limpieza. En Windows, `pipe_test` añade escrituras vacías y dos
bloques de 64 KiB. `desktop_test` prueba la entrega de rutas en un bus privado
de Linux. `gui_test` usa una ventana real y marca la omisión con código 77
cuando no hay escritorio. `http_test` solo escucha en la interfaz local.
`transcription_test` requiere un WAV breve con voz y un modelo, admite Silero
local y comprueba dos transcripciones homónimas y un fallo intermedio.
También inicia una carpeta con voz real y comprueba que el lote excluye
subcarpetas, archivos manuales y URL pendientes. `gui_test` verifica que
agregar archivos o una URL por separado no dispara el procesamiento.
Véanse las [opciones de compilación](../docs/COMPILACION.md#verificación-de-esta-revisión).

## Cómo agregar

**Nuevo check:** crea `qa/checks/<NN>-<categoria>-<nombre>.check.sh` con `#!/usr/bin/env bash` y opcionalmente:
```bash
# qa:description=Qué hace
# qa:depends=build-configure
```
El runner lo descubre por `NN` (orden) y categoría. Sin tocar `run.sh`.

**Nuevo test C:** crea `qa/tests/<categoria>/<nombre>/test.c` + `test.cmake`:
```cmake
ana_add_test(
    NAME mi_test
    CATEGORY unit
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES ana_core
    DEFINITIONS FOO=1
)
```

## Categorías

Derivadas del nombre (`validation`, `build`, `unit`, `integration`, `lint`...). Añadir categoría = usar ese prefijo en el check o `CATEGORY`/`LABELS` en CTest.

## Dependencias

Declarativas vía `# qa:depends=...` (checks) y `DEPENDS`/`FIXTURES_*` en CTest. Si una dependencia falla, el dependiente queda `BLOCKED`.

## Salida

Cada check genera `build/<preset>/qa/<timestamp>/<id>.log` y CTest `ctest.log` + `ctest-junit.xml`. Resumen muestra `PASS/FAIL/BLOCKED/SKIP/TOTAL` y el exit final es `1` si hay cualquier `FAIL`/`BLOCKED`.
