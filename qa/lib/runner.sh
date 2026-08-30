#!/usr/bin/env bash
# qa/lib/runner.sh — utilidades compartidas del runner QA.
# Uso: source "$qa_lib/runner.sh"
# No ejecuta nada por sí mismo.

qa_parse_id() {
    local base
    base="$(basename "$1")"
    # 10-validation-shell-syntax.check.sh -> validation-shell-syntax
    base="${base#[0-9][0-9]-}"
    base="${base%.check.sh}"
    printf '%s' "$base"
}

qa_parse_category() {
    local id
    id="$(qa_parse_id "$1")"
    printf '%s' "${id%%-*}"
}

qa_parse_order() {
    local base
    base="$(basename "$1")"
    printf '%s' "${base%%-*}"
}

qa_parse_depends() {
    # Extrae "# qa:depends=..." (coma separada). Devuelve lista con comas normalizadas.
    local file="$1"
    local line
    line="$(grep -E '^[[:space:]]*#[[:space:]]*qa:depends=' "$file" 2>/dev/null | head -n1 | sed -E 's/.*qa:depends=//' | tr -d ' ')" || true
    printf '%s' "$line"
}

qa_parse_description() {
    local file="$1"
    local line
    line="$(grep -E '^[[:space:]]*#[[:space:]]*qa:description=' "$file" 2>/dev/null | head -n1 | sed -E 's/.*qa:description=//' | sed 's/^[[:space:]]*//')" || true
    if [ -n "$line" ]; then
        printf '%s' "$line"
    else
        qa_parse_id "$file"
    fi
}

qa_slug_to_env() {
    # validation-shell-syntax -> VALIDATION_SHELL_SYNTAX (para logs)
    printf '%s' "$1" | tr 'a-z-' 'A-Z_' 
}

qa_format_duration() {
    local ms="$1"
    # ms -> s con 2 decimales, forzando locale C para evitar coma decimal
    LC_ALL=C awk "BEGIN{printf \"%.2f\", $ms/1000}"
}
