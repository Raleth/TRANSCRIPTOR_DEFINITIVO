#!/usr/bin/env bash
# qa:description=Valida sintaxis de scripts shell (sh -n / bash -n)
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
err=0
# Recolecta todos los .sh del proyecto (excluye vcpkg y build)
mapfile -t files < <(find "$repo" -type f -name '*.sh' \
    -not -path "$repo/build/*" \
    -not -path "$repo/vcpkg/*" \
    -not -path "$repo/vcpkg_installed/*" \
    -not -path "$repo/.cache/*" | sort)

if [ "${#files[@]}" -eq 0 ]; then
    echo "shell-syntax: no se encontraron .sh"
    exit 0
fi

for f in "${files[@]}"; do
    rel="${f#$repo/}"
    if ! sh -n "$f" 2>&1; then
        echo "FAIL shell-syntax: sh -n $rel"
        err=1
    else
        echo "OK sh -n $rel"
    fi
    # bash -n solo si bash disponible y script es bash
    if command -v bash >/dev/null 2>&1; then
        if head -n1 "$f" | grep -q 'bash'; then
            if ! bash -n "$f" 2>&1; then
                echo "FAIL shell-syntax: bash -n $rel"
                err=1
            fi
        fi
    fi
done
exit "$err"
