#!/usr/bin/env bash
set -euo pipefail

repo="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)"

usage() {
    cat <<'HELP'
Uso:
  build.sh <linux|windows> [--debug] [--clean] [--no-test]
  build.sh clean [linux|windows] [--debug]
  build.sh help

Release por defecto. Las compilaciones son incrementales (--no-clean).
--clean recrea el directorio del preset antes de configurar.
--no-test omite la compilación y ejecución de los tests.
clean sin plataforma usa la del host. Se conservan las dependencias de vcpkg.
HELP
}

fail() {
    printf 'build.sh: %s\n' "$*" >&2
    exit 2
}

if [[ "${1:-help}" == help || "${1:-}" == -h || "${1:-}" == --help ]]; then
    usage
    exit 0
fi

clean_only=0
clean_first=0
debug=0
testing=ON
if [[ "$1" == clean ]]; then
    clean_only=1
    shift
fi

target=""
if [[ "${1:-}" == linux || "${1:-}" == windows ]]; then
    target="$1"
    shift
fi
while [[ $# -gt 0 ]]; do
    case "$1" in
        help|-h|--help) usage; exit 0 ;;
        --debug) debug=1 ;;
        --clean) clean_first=1 ;;
        --no-clean) clean_first=0 ;;
        --no-test) testing=OFF ;;
        *) fail "opción desconocida: $1 (consulta build.sh help)" ;;
    esac
    shift
done

case "$(uname -s)" in
    Linux) host=linux ;;
    MINGW*|MSYS*|CYGWIN*|Windows_NT) host=windows ;;
    *) fail "sistema anfitrión sin preset (consulta README.es.md)" ;;
esac

if [[ "$clean_only" == 1 ]]; then
    [[ "$clean_first" == 0 && "$testing" == ON ]] || fail "clean admite únicamente la plataforma y --debug"
    target="${target:-$host}"
else
    [[ -n "$target" ]] || fail "indica linux o windows (consulta build.sh help)"
    [[ "$target" == "$host" ]] || fail "el preset $target requiere un host $target"
    case "$(uname -m)" in
        x86_64|amd64|AMD64) ;;
        *) fail "los presets requieren un host x64" ;;
    esac
fi

preset="$target"
if [[ "$debug" == 1 ]]; then
    preset="$preset-debug"
fi
build_dir="$repo/build/$preset"

require() {
    command -v "$1" >/dev/null 2>&1 || fail "falta $1 en PATH (consulta README.es.md)"
}

clean_build() {
    if [[ ! -e "$build_dir" && ! -L "$build_dir" ]]; then
        printf 'No hay build en %s\n' "$build_dir"
        return
    fi
    if [[ -L "$repo/build" || -L "$build_dir" || ! -f "$build_dir/CMakeCache.txt" ]] ||
       ! grep -Fxq "CMAKE_HOME_DIRECTORY:INTERNAL=$repo" "$build_dir/CMakeCache.txt"; then
        fail "no se reconoce un directorio de CMake de este repositorio: $build_dir"
    fi
    printf 'Limpiando %s\n' "$build_dir"
    cmake -E rm -r -- "$build_dir"
}

require cmake
if [[ "$host" == windows ]]; then
    require cygpath
    repo="$(cygpath -am "$repo")"
    build_dir="$repo/build/$preset"
fi
if [[ "$clean_only" == 1 ]]; then
    clean_build
    exit 0
fi

require git
require ninja
if [[ "$testing" == ON ]]; then
    require ctest
fi
if [[ "$host" == linux ]]; then
    for tool in curl tar zip unzip pkg-config make; do
        require "$tool"
    done
else
    require cl.exe
fi

cd "$repo"
cmake --list-presets >/dev/null
if [[ "$clean_first" == 1 ]]; then
    clean_build
fi

cmake --preset "$preset" -DBUILD_TESTING="$testing"
cmake --build --preset "$preset"
if [[ "$testing" == ON ]]; then
    ctest --preset "$preset"
fi

executable="$build_dir/transcriptor"
if [[ "$target" == windows ]]; then
    executable="$executable.exe"
fi
[[ -f "$executable" ]] || fail "falta el ejecutable esperado: $executable"
printf 'Listo en %s\n' "$executable"
