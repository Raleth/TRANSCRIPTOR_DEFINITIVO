#!/usr/bin/env bash
set -uo pipefail
root="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
exec "$root/qa/run.sh" "$@"
