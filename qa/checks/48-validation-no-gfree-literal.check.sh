#!/usr/bin/env bash
# qa:description=BUG-2026-09-15T124500: download.c no debe liberar memoria ajena (g_free sobre 'base' o literales)
set -euo pipefail
cd "$(dirname "$0")/../.."

if grep -n "g_free (base)" src/download.c; then
    echo "ERROR: g_free(base) libera un literal (YTDLP_ASSET) — UB y warning -Wdiscarded-qualifiers"
    exit 1
fi
echo "OK: sin g_free sobre memoria ajena en download.c"
