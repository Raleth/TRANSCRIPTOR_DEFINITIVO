#!/usr/bin/env bash
set -euo pipefail

# build.sh — compilación simplificada de Ana-Trans con un solo comando.
#
# Uso:
#   ./build.sh linux              compila la versión Linux (build/linux)
#   ./build.sh windows            compila la versión Windows (build/windows)
#   ./build.sh <target> --no-clean  conserva la build anterior ( incremental)
#   ./build.sh <target> --no-test   compila sin ejecutar los tests
#   ./build.sh clean <target>       solo borra build/<target>
#
# Por defecto cada compilación BORRA build/<target> antes de configurar, de
# modo que nunca quedan artefactos de una build anterior mezclados. Los
# binarios de las dependencias (vcpkg_installed/) se conservan: no se
# recompilan GTK, ffmpeg ni whisper.cpp.
# Los tests de qa/tests/ se compilan siempre y, salvo --no-test, se ejecutan
# con ctest al terminar.

repo="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"

usage() {
    sed -n '3,17p' "$0"
}

target=""
no_clean=0
run_tests=1
clean_only=0

while [ $# -gt 0 ]; do
    case "$1" in
        linux|windows) target="$1" ;;
        clean) clean_only=1 ;;
        --no-clean) no_clean=1 ;;
        --no-test) run_tests=0 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "build.sh: opción desconocida: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

if [ -z "$target" ]; then
    echo "build.sh: falta el objetivo (linux o windows)" >&2
    usage >&2
    exit 2
fi

build_dir="$repo/build/$target"

# El preset de Windows solo existe en un host Windows.
if [ "$target" = "windows" ]; then
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*|Windows_NT) ;;
        *)
            echo "build.sh: 'windows' solo se puede compilar desde Windows (host: $(uname -s))" >&2
            exit 2
            ;;
    esac
fi

remove_build_dir() {
    if [ -d "$build_dir" ]; then
        echo "Borrando la build anterior: $build_dir"
        rm -rf "$build_dir"
        echo "Build anterior eliminada correctamente."
    else
        echo "No hay build previa en $build_dir"
    fi
}

if [ "$clean_only" -eq 1 ]; then
    remove_build_dir
    exit 0
fi

cd "$repo"

if [ "$no_clean" -eq 0 ]; then
    remove_build_dir
fi

echo "Configurando ($target)…"
cmake --preset "$target"

echo "Compilando…"
cmake --build --preset "$target"

echo
if [ "$run_tests" -eq 1 ]; then
    echo "Ejecutando tests (ctest)…"
    ctest --test-dir "$build_dir" --output-on-failure
else
    echo "Tests omitidos (--no-test)."
fi

echo
case "$target" in
    linux)   echo "Listo: $build_dir/transcriptor" ;;
    windows) echo "Listo: $build_dir/transcriptor.exe" ;;
esac
