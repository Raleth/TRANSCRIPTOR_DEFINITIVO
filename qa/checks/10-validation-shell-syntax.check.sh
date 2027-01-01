#!/usr/bin/env bash
# qa:description=Valida sintaxis de cada script con la shell de su shebang
set -u
repo="${QA_REPO_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}"
err=0
# Recolecta todos los .sh del proyecto (excluye vcpkg y build)
mapfile -t files < <(find "$repo" \
    \( -path "$repo/build" -o -path "$repo/vcpkg" -o -path "$repo/vcpkg_installed" -o -path "$repo/.cache" \) -prune \
    -o -type f -name '*.sh' -print | sort)

if [ "${#files[@]}" -eq 0 ]; then
    echo "shell-syntax: no se encontraron .sh"
    exit 0
fi

for f in "${files[@]}"; do
    rel="${f#$repo/}"
    interpreter=sh
    IFS= read -r shebang < "$f"
    if [[ "$shebang" == '#!'*bash* ]]; then
        interpreter=bash
    fi
    if "$interpreter" -n "$f" 2>&1; then
        echo "OK $interpreter -n $rel"
    else
        echo "FAIL shell-syntax: $interpreter -n $rel"
        err=1
    fi
done
exit "$err"
