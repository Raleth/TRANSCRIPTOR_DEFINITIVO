#!/usr/bin/env bash
set -uo pipefail

# qa/run.sh — runner extensible de QA para Ana-Trans.
# Descubre checks en qa/checks/*.check.sh y tests CTest tras compilar.
# Uso: qa/run.sh [--list] [--group <cat>] [--check <id>] [--test <ctest_name>] [--verbose] [--fail-fast] [--preset <name>]

# ---------------------------------------------------------------------------
# Rutas y entorno
# ---------------------------------------------------------------------------
qa_root="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(CDPATH= cd -- "$qa_root/.." && pwd)"
checks_dir="$qa_root/checks"
qa_lib="$qa_root/lib/runner.sh"
build_preset="${QA_PRESET:-linux}"
build_dir="$repo_root/build/$build_preset"
timestamp="$(date +%Y%m%d-%H%M%S)"
log_dir="$build_dir/qa/$timestamp"

# shellcheck disable=SC1090
source "$qa_lib"

# ---------------------------------------------------------------------------
# Argumentos
# ---------------------------------------------------------------------------
do_list=0
do_verbose=0
do_fail_fast=0
filter_group=""
filter_check=""
filter_test=""
show_help=0

while [ $# -gt 0 ]; do
    case "$1" in
        --list) do_list=1; shift ;;
        --group) filter_group="${2:-}"; shift 2 ;;
        --check) filter_check="${2:-}"; shift 2 ;;
        --test) filter_test="${2:-}"; shift 2 ;;
        --verbose) do_verbose=1; shift ;;
        --fail-fast) do_fail_fast=1; shift ;;
        --preset) build_preset="$2"; build_dir="$repo_root/build/$build_preset"; log_dir="$build_dir/qa/$timestamp"; shift 2 ;;
        --help|-h) show_help=1; shift ;;
        *) echo "qa: opción desconocida: $1" >&2; show_help=1; shift ;;
    esac
done

if [ "$show_help" -eq 1 ]; then
    cat <<USAGE
Uso: ./test.sh [opciones]
     qa/run.sh [opciones]

Opciones:
  --list              Lista checks y tests disponibles
  --group <cat>       Ejecuta solo categoría (validation, build, integration, unit)
  --check <id>        Ejecuta solo un check (ej: validation-i18n)
  --test <name>       Ejecuta solo un test CTest (ej: backend_test)
  --verbose           Muestra salida completa de cada check
  --fail-fast         Detiene al primer fallo
  --preset <name>     Preset CMake (por defecto: linux)
  --help              Esta ayuda

Ejemplos:
  ./test.sh
  ./test.sh --list
  ./test.sh --group validation
  ./test.sh --check validation-i18n --verbose
  ./test.sh --test backend_test
USAGE
    exit 0
fi

# ---------------------------------------------------------------------------
# Descubrimiento de checks
# ---------------------------------------------------------------------------
if [ ! -d "$checks_dir" ]; then
    echo "qa: no existe $checks_dir" >&2
    exit 2
fi

# find ordenado por orden numérico
mapfile -t all_checks < <(find "$checks_dir" -maxdepth 1 -type f -name '[0-9][0-9]-*.check.sh' | sort)

if [ "${#all_checks[@]}" -eq 0 ]; then
    echo "qa: no se encontraron checks en $checks_dir" >&2
    exit 2
fi

declare -a check_ids=()
declare -a check_cats=()
declare -a check_orders=()
declare -a check_depends=()
declare -a check_descs=()
declare -A check_file_by_id=()
declare -A check_order_by_id=()

for f in "${all_checks[@]}"; do
    id="$(qa_parse_id "$f")"
    cat="$(qa_parse_category "$f")"
    ord="$(qa_parse_order "$f")"
    dep="$(qa_parse_depends "$f")"
    desc="$(qa_parse_description "$f")"
    check_ids+=("$id")
    check_cats+=("$cat")
    check_orders+=("$ord")
    check_depends+=("$dep")
    check_descs+=("$desc")
    check_file_by_id["$id"]="$f"
    check_order_by_id["$id"]="$ord"
done

# Validar dependencias
for i in "${!check_ids[@]}"; do
    dep_list="${check_depends[$i]}"
    if [ -z "$dep_list" ]; then continue; fi
    IFS=',' read -ra deps <<< "$dep_list"
    for d in "${deps[@]}"; do
        d="$(echo "$d" | xargs)"
        [ -z "$d" ] && continue
        if [ -z "${check_file_by_id[$d]:-}" ]; then
            echo "qa: dependencia no encontrada: ${check_ids[$i]} -> $d" >&2
            exit 2
        fi
        # orden: dependencia debe tener número menor
        ord_self="${check_order_by_id[${check_ids[$i]}]}"
        ord_dep="${check_order_by_id[$d]}"
        if [ "$ord_dep" -ge "$ord_self" ] 2>/dev/null; then
            echo "qa: orden inválido: ${check_ids[$i]} ($ord_self) depende de $d ($ord_dep) que no es anterior" >&2
            exit 2
        fi
    done
done

# ---------------------------------------------------------------------------
# --list
# ---------------------------------------------------------------------------
if [ "$do_list" -eq 1 ]; then
    echo "Ana-Trans QA — checks descubiertos ($checks_dir)"
    printf '  %-8s %-12s %-28s %s\n' "ORDEN" "CATEGORÍA" "ID" "DESCRIPCIÓN"
    for i in "${!check_ids[@]}"; do
        printf '  %-8s %-12s %-28s %s\n' "${check_orders[$i]}" "${check_cats[$i]}" "${check_ids[$i]}" "${check_descs[$i]}"
        if [ -n "${check_depends[$i]}" ]; then
            printf '           depende de: %s\n' "${check_depends[$i]}"
        fi
    done
    echo ""
    echo "Categorías disponibles: $(printf '%s\n' "${check_cats[@]}" | sort -u | tr '\n' ' ')"
    echo ""
    echo "Tests CTest:"
    if [ -f "$build_dir/CTestTestfile.cmake" ]; then
        # list via ctest -N (más fiable que parsear CMake)
        if command -v ctest >/dev/null 2>&1; then
            ctest --test-dir "$build_dir" -N 2>/dev/null | sed 's/^/  /' || echo "  (no se pudo listar)"
        else
            grep -E 'add_test\(' "$build_dir/CTestTestfile.cmake" 2>/dev/null | sed 's/^/  /' || echo "  (sin CTestTestfile)"
        fi
    else
        echo "  (aún no compilado — ejecuta ./test.sh para generar build/$build_preset)"
        # listar descriptores esperados
        if [ -d "$qa_root/tests" ]; then
            find "$qa_root/tests" -name 'test.cmake' 2>/dev/null | sed 's/^/  descriptor: /' || true
        fi
    fi
    exit 0
fi

# ---------------------------------------------------------------------------
# Filtro: qué checks ejecutar
# ---------------------------------------------------------------------------
declare -A want_check=()
need_ctest=1

if [ -n "$filter_check" ]; then
    if [ -z "${check_file_by_id[$filter_check]:-}" ]; then
        echo "qa: check no encontrado: $filter_check" >&2
        echo "Disponibles: ${check_ids[*]}" >&2
        exit 2
    fi
    want_check["$filter_check"]=1
    need_ctest=0
    # si además filtran --test, sí quieren ctest
    if [ -n "$filter_test" ]; then need_ctest=1; fi
elif [ -n "$filter_group" ]; then
    for i in "${!check_ids[@]}"; do
        if [ "${check_cats[$i]}" = "$filter_group" ]; then
            want_check["${check_ids[$i]}"]=1
        fi
    done
    if [ "${#want_check[@]}" -eq 0 ]; then
        # grupo no es de checks sino de tests (ej: integration)
        # en ese caso no ejecutar checks, solo ctest con label
        need_ctest=1
    else
        # grupos validation/build no necesitan ctest
        if [ "$filter_group" = "validation" ] || [ "$filter_group" = "build" ]; then
            need_ctest=0
        fi
        if [ -n "$filter_test" ]; then need_ctest=1; fi
    fi
elif [ -n "$filter_test" ]; then
    # solo test específico, no checks salvo dependencias si el test necesita build
    # Si piden test, igualmente necesitamos build, así que ejecutamos checks de build
    # pero filtramos checks para que solo build se ejecute (o todo si no se especifica)
    # Decisión: si solo --test, ejecutar todos los checks de build + el test
    for i in "${!check_ids[@]}"; do
        if [[ "${check_cats[$i]}" == build* ]]; then
            want_check["${check_ids[$i]}"]=1
        fi
    done
    # si no hay checks de build, igual ejecuta test
else
    # sin filtro: todos
    for id in "${check_ids[@]}"; do want_check["$id"]=1; done
fi

# Cierre transitivo de dependencias
changed=1
while [ "$changed" -eq 1 ]; do
    changed=0
    for id in "${!want_check[@]}"; do
        dep_list="$(qa_parse_depends "${check_file_by_id[$id]}")"
        [ -z "$dep_list" ] && continue
        IFS=',' read -ra deps <<< "$dep_list"
        for d in "${deps[@]}"; do
            d="$(echo "$d" | xargs)"
            [ -z "$d" ] && continue
            if [ -z "${want_check[$d]:-}" ]; then
                want_check["$d"]=1
                changed=1
            fi
        done
    done
done

# Si filtro fue --group integration/unit y no había checks, want_check queda vacío
# En ese caso no ejecutamos checks, solo ctest
run_checks=1
if [ "${#want_check[@]}" -eq 0 ] && [ -n "$filter_group" ]; then
    run_checks=0
fi
if [ -n "$filter_test" ] && [ -z "$filter_group" ] && [ -z "$filter_check" ]; then
    # --test solo: ya marcamos build checks
    :
fi

# ---------------------------------------------------------------------------
# Ejecución
# ---------------------------------------------------------------------------
mkdir -p "$log_dir"

echo "Ana-Trans QA"
echo "Build: $build_dir"
echo "Logs: $log_dir"
echo ""

total=0
pass=0
fail=0
blocked=0
skip=0

declare -A status_by_id=()

# ordenar want_check por orden numérico
mapfile -t sorted_want < <(
    for id in "${!want_check[@]}"; do
        printf '%s %s\n' "${check_order_by_id[$id]}" "$id"
    done | sort -n | awk '{print $2}'
)

idx=0
for id in "${sorted_want[@]}"; do
    if [ "$run_checks" -eq 0 ]; then break; fi
    file="${check_file_by_id[$id]}"
    cat="$(qa_parse_category "$file")"
    ord="$(qa_parse_order "$file")"

    # filtro fino: si --group y este check no es del grupo pero es dependencia, igual se ejecuta
    # ya está en want_check, así que se ejecuta

    idx=$((idx+1))
    total=$((total+1))

    # comprobar dependencias bloqueadas
    dep_list="$(qa_parse_depends "$file")"
    is_blocked=0
    blocked_by=""
    if [ -n "$dep_list" ]; then
        IFS=',' read -ra deps <<< "$dep_list"
        for d in "${deps[@]}"; do
            d="$(echo "$d" | xargs)"
            [ -z "$d" ] && continue
            if [ "${status_by_id[$d]:-}" != "PASS" ]; then
                is_blocked=1
                blocked_by="$d (${status_by_id[$d]:-no ejecutado})"
                break
            fi
        done
    fi

    if [ "$is_blocked" -eq 1 ]; then
        status_by_id["$id"]="BLOCKED"
        blocked=$((blocked+1))
        printf '[%d/%d] BLOCKED %s (%s)\n' "$idx" "${#sorted_want[@]}" "$id" "$blocked_by"
        printf '        Log: %s/%s.log (no ejecutado)\n' "$log_dir" "$id"
        continue
    fi

    log_file="$log_dir/${id}.log"
    printf '[%d/%d] RUN  %s (%s)\n' "$idx" "${#sorted_want[@]}" "$id" "$(qa_parse_description "$file")"

    start_ms="$(date +%s%3N 2>/dev/null || date +%s)"
    # Ejecutar con repo_root como referencia y con variables QA_*
    QA_REPO_ROOT="$repo_root" QA_BUILD_DIR="$build_dir" QA_LOG_DIR="$log_dir" QA_PRESET="$build_preset" bash "$file" >"$log_file" 2>&1
    rc=$?
    end_ms="$(date +%s%3N 2>/dev/null || date +%s)"
    dur_ms=$((end_ms - start_ms))
    dur_s="$(qa_format_duration "$dur_ms")"

    if [ "$rc" -eq 0 ]; then
        status_by_id["$id"]="PASS"
        pass=$((pass+1))
        printf '[%d/%d] PASS  %s (%s s)\n' "$idx" "${#sorted_want[@]}" "$id" "$dur_s"
        if [ "$do_verbose" -eq 1 ]; then
            sed 's/^/        | /' "$log_file"
        fi
    elif [ "$rc" -eq 77 ]; then
        status_by_id["$id"]="SKIP"
        skip=$((skip+1))
        printf '[%d/%d] SKIP  %s (%s s, exit 77)\n' "$idx" "${#sorted_want[@]}" "$id" "$dur_s"
        sed 's/^/        | /' "$log_file"
    else
        status_by_id["$id"]="FAIL"
        fail=$((fail+1))
        printf '[%d/%d] FAIL  %s (%s s, exit %d)\n' "$idx" "${#sorted_want[@]}" "$id" "$dur_s" "$rc"
        printf '        Log: %s\n' "$log_file"
        sed 's/^/        | /' "$log_file"
        if [ "$do_fail_fast" -eq 1 ]; then
            # marcar restantes como BLOCKED
            remaining=$(( ${#sorted_want[@]} - idx ))
            if [ "$remaining" -gt 0 ]; then
                echo "  --fail-fast: abortando checks restantes"
            fi
            # no break inmediato, pero siguientes iteraciones serán BLOCKED por dependencia o podemos forzar
            # marcar manualmente los no ejecutados como BLOCKED
            for j in $(seq $((idx+1)) "${#sorted_want[@]}"); do
                nid="${sorted_want[$((j-1))]}"
                if [ -z "${status_by_id[$nid]:-}" ]; then
                    status_by_id["$nid"]="BLOCKED"
                    blocked=$((blocked+1))
                    total=$((total+1))
                fi
            done
            break
        fi
    fi
    echo ""
done

# ---------------------------------------------------------------------------
# CTest (si corresponde)
# ---------------------------------------------------------------------------
ctest_rc=0
ctest_log="$log_dir/ctest.log"
ctest_junit="$log_dir/ctest-junit.xml"

# decidir si ejecutar ctest
do_ctest=0
if [ "$need_ctest" -eq 1 ]; then
    # no ejecutar ctest si algún check de build falló/bloqueado
    has_build_fail=0
    for id in "${!status_by_id[@]}"; do
        if [[ "$id" == build-* ]] && [ "${status_by_id[$id]}" != "PASS" ]; then
            has_build_fail=1
        fi
    done
    # si filtran por group validation/build y no piden test, no
    if [ -n "$filter_group" ] && [[ "$filter_group" == validation || "$filter_group" == build ]]; then
        do_ctest=0
    elif [ -n "$filter_check" ] && [ -z "$filter_test" ]; then
        do_ctest=0
    else
        if [ "$has_build_fail" -eq 1 ]; then
            echo "CTest: BLOCKED (dependencia build fallida)"
            blocked=$((blocked+1))
            total=$((total+1))
            ctest_rc=1
            do_ctest=0
        else
            do_ctest=1
        fi
    fi
fi

if [ "$do_ctest" -eq 1 ]; then
    if [ ! -f "$build_dir/CTestTestfile.cmake" ]; then
        echo "CTest: no encontrado ($build_dir/CTestTestfile.cmake) — ¿falta build? Ejecuta 30-build-configure y 40-build-compile"
        echo "       Log: $ctest_log"
        fail=$((fail+1))
        total=$((total+1))
        ctest_rc=1
        echo "ctest no configurado" > "$ctest_log"
    else
        if ! command -v ctest >/dev/null 2>&1; then
            echo "CTest: SKIP (ctest no instalado)"
            skip=$((skip+1)); total=$((total+1))
        else
            ctest_args=(--test-dir "$build_dir" --output-on-failure --no-tests=error --output-junit "$ctest_junit")
            if [ -n "$filter_test" ]; then
                ctest_args+=(-R "^${filter_test}\$")
            elif [ -n "$filter_group" ] && [[ "$filter_group" != "validation" && "$filter_group" != "build" ]]; then
                ctest_args+=(-L "$filter_group")
            fi
            echo "CTest: ${ctest_args[*]}"
            total=$((total+1))
            if ctest "${ctest_args[@]}" 2>&1 | tee "$ctest_log"; then
                echo "CTest: PASS"
                pass=$((pass+1))
            else
                ctest_rc=$?
                echo "CTest: FAIL (exit $ctest_rc)"
                echo "  Log: $ctest_log"
                echo "  JUnit: $ctest_junit"
                fail=$((fail+1))
            fi
        fi
    fi
    echo ""
fi

# ---------------------------------------------------------------------------
# Resumen
# ---------------------------------------------------------------------------
echo "Resumen"
printf 'PASS    %d\n' "$pass"
printf 'FAIL    %d\n' "$fail"
printf 'BLOCKED %d\n' "$blocked"
printf 'SKIP    %d\n' "$skip"
printf 'TOTAL   %d\n' "$total"
echo "Logs: $log_dir"

if [ "$fail" -gt 0 ] || [ "$blocked" -gt 0 ]; then
    exit 1
fi
if [ "$total" -eq 0 ]; then
    echo "qa: nada que ejecutar" >&2
    exit 2
fi
exit 0
