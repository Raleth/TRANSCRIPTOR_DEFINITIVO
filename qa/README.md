# QA — Sistema unificado de verificación

Punto de entrada único:

```sh
./test.sh                # todo
./test.sh --list         # qué se ejecutará
./test.sh --group validation
./test.sh --check validation-i18n --verbose
./test.sh --test backend_test
```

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
│   └── 40-build-compile.check.sh
└── tests/
    ├── CMakeLists.txt  # descubre test.cmake automáticamente
    └── integration/
        ├── backend/test.c + test.cmake
        ├── i18n-catalogs/test.c + test.cmake
        └── i18n-layout/test.c + test.cmake
```

`scripts/build-mo.sh` y `scripts/download-ggml-model.sh` permanecen en `scripts/` por ser operativos, no verificaciones.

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
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c" "${PROJECT_SOURCE_DIR}/src/foo.c"
    LIBRARIES PkgConfig::GTK4
    DEFINITIONS FOO=1
)
```

## Categorías

Derivadas del nombre (`validation`, `build`, `unit`, `integration`, `lint`...). Añadir categoría = usar ese prefijo en el check o `CATEGORY`/`LABELS` en CTest.

## Dependencias

Declarativas vía `# qa:depends=...` (checks) y `DEPENDS`/`FIXTURES_*` en CTest. Si una dependencia falla, el dependiente queda `BLOCKED`.

## Salida

Cada check genera `build/<preset>/qa/<timestamp>/<id>.log` y CTest `ctest.log` + `ctest-junit.xml`. Resumen muestra `PASS/FAIL/BLOCKED/SKIP/TOTAL` y el exit final es `1` si hay cualquier `FAIL`/`BLOCKED`.
