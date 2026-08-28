#!/bin/sh
# check-i18n.sh — verifica los catálogos de traducción:
#   1. msgfmt -c valida cada .po (sintaxis y formato).
#   2. Los metadatos del idioma coinciden con el catálogo compilado.
#   3. Todos los .po tienen las mismas claves que es.po (la base).
#   4. Los placeholders (%s, %d, %u, %%) del msgstr coinciden con el msgid.
# Uso: scripts/check-i18n.sh   (salida 0 = todo correcto)

set -e

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
po_dir="$script_dir/../po"
locale_dir="$script_dir/../locale"
base="es.po"
errores=0

po_header_value() {
    field="$1"
    po="$2"
    awk -v field="$field" '
        index($0, "\"" field ": ") == 1 {
            value=substr($0, length(field) + 4)
            sub(/\\n"$/, "", value)
            print value
            exit
        }
    ' "$po"
}

if ! command -v msgfmt >/dev/null 2>&1; then
    echo "check-i18n: msgfmt no encontrado; no se puede validar."
    exit 2
fi
if ! command -v msgunfmt >/dev/null 2>&1; then
    echo "check-i18n: msgunfmt no encontrado; no se puede validar."
    exit 2
fi

# 1) Sintaxis de cada .po
for po in "$po_dir"/*.po; do
    [ -f "$po" ] || continue
    lang="$(basename "$po" .po)"
    mo="$locale_dir/$lang/LC_MESSAGES/transcriptor.mo"
    metadata="$locale_dir/$lang/transcriptor.lang"
    language="$(po_header_value Language "$po")"
    display_name="$(po_header_value X-Display-Name "$po")"
    direction="$(po_header_value X-Text-Direction "$po")"
    if [ "$language" != "$lang" ]; then
        echo "ERROR ($lang): Language no coincide con el nombre del archivo"
        errores=$((errores + 1))
    fi
    if [ -z "$display_name" ]; then
        echo "ERROR ($lang): falta X-Display-Name"
        errores=$((errores + 1))
    fi
    case "$direction" in
        ltr|rtl) ;;
        *)
            echo "ERROR ($lang): X-Text-Direction debe ser ltr o rtl"
            errores=$((errores + 1))
            ;;
    esac
    if [ ! -f "$mo" ]; then
        echo "ERROR: falta el catálogo compilado para $lang: $mo"
        errores=$((errores + 1))
    elif ! msgunfmt "$mo" >/dev/null 2>&1; then
        echo "ERROR: catálogo compilado inválido para $lang: $mo"
        errores=$((errores + 1))
    fi
    if ! msgfmt -c -o /dev/null "$po" 2>/dev/null; then
        echo "ERROR: sintaxis inválida en $(basename "$po")"
        errores=$((errores + 1))
    fi
    if [ ! -f "$metadata" ]; then
        echo "ERROR: faltan metadatos compilados para $lang: $metadata"
        errores=$((errores + 1))
    else
        metadata_code="$(awk -F= '$1 == "code" { print $2; exit }' "$metadata")"
        metadata_name="$(awk 'index($0, "name=") == 1 { print substr($0, 6); exit }' "$metadata")"
        metadata_direction="$(awk -F= '$1 == "direction" { print $2; exit }' "$metadata")"
        if [ "$metadata_code" != "$lang" ]; then
            echo "ERROR ($lang): código incorrecto en $metadata"
            errores=$((errores + 1))
        fi
        if [ "$metadata_name" != "$display_name" ]; then
            echo "ERROR ($lang): nombre inconsistente entre PO y metadatos"
            errores=$((errores + 1))
        fi
        if [ "$metadata_direction" != "$direction" ]; then
            echo "ERROR ($lang): dirección inconsistente entre PO y metadatos"
            errores=$((errores + 1))
        fi
    fi
done

# No permitir catálogos generados para idiomas que ya no tienen fuente .po.
for mo in "$locale_dir"/*/LC_MESSAGES/transcriptor.mo; do
    [ -f "$mo" ] || continue
    lang_dir="$(dirname "$(dirname "$mo")")"
    lang="$(basename "$lang_dir")"
    if [ ! -f "$po_dir/$lang.po" ]; then
        echo "ERROR: catálogo sin fuente .po: $mo"
        errores=$((errores + 1))
    fi
done

# No permitir metadatos generados para idiomas que ya no tienen fuente .po.
for metadata in "$locale_dir"/*/transcriptor.lang; do
    [ -f "$metadata" ] || continue
    lang_dir="$(dirname "$metadata")"
    lang="$(basename "$lang_dir")"
    if [ ! -f "$po_dir/$lang.po" ]; then
        echo "ERROR: metadatos sin fuente .po: $metadata"
        errores=$((errores + 1))
    fi
done

# 2) y 3) Comparación de claves y placeholders
extraer_msgids() {
    awk '
        /^msgid "/ {
            line=$0
            sub(/^msgid "/, "", line)
            sub(/"$/, "", line)
            print line
        }
    ' "$1"
}

placeholders() {
    printf '%s' "$1" | grep -o '%[sd u%]' | sort | tr '\n' ' '
}

base_keys="$(mktemp)"
extraer_msgids "$po_dir/$base" | sort > "$base_keys"

for po in "$po_dir"/*.po; do
    [ -f "$po" ] || continue
    lang="$(basename "$po" .po)"
    [ "$lang" = es ] && continue

    this_keys="$(mktemp)"
    extraer_msgids "$po" | sort > "$this_keys"

    faltan="$(comm -23 "$base_keys" "$this_keys")"
    sobran="$(comm -13 "$base_keys" "$this_keys")"
    if [ -n "$faltan" ]; then
        echo "ERROR ($lang): faltan $([ "$(printf '%s\n' "$faltan" | wc -l)" -gt 1 ] && echo claves || echo clave):"
        printf '%s\n' "$faltan" | sed 's/^/    - /'
        errores=$((errores + 1))
    fi
    if [ -n "$sobran" ]; then
        echo "AVISO ($lang): claves extra (no están en es.po):"
        printf '%s\n' "$sobran" | sed 's/^/    - /'
    fi

    # 3) placeholders por entrada
    awk '
        /^msgid "/ { m=$0; sub(/^msgid "/, "", m); sub(/"$/, "", m); in_msgid=1; s=""; next }
        /^msgstr "/ { in_msgid=0; s=$0; sub(/^msgstr "/, "", s); sub(/"$/, "", s); print m "\t" s }
    ' "$po" > "$this_keys.tab"

    while IFS="$(printf '\t')" read -r mid mstr; do
        ph_mid="$(placeholders "$mid")"
        ph_mst="$(placeholders "$mstr")"
        if [ "$ph_mid" != "$ph_mst" ]; then
            echo "ERROR ($lang): placeholders distintos en: $mid"
            echo "    msgid : $ph_mid"
            echo "    msgstr: $ph_mst"
            errores=$((errores + 1))
        fi
    done < "$this_keys.tab"

    rm -f "$this_keys" "$this_keys.tab"
done

rm -f "$base_keys"

if [ "$errores" -eq 0 ]; then
    echo "check-i18n: OK (todos los catálogos válidos, completos y coherentes)."
else
    echo "check-i18n: $errores error(es)."
    exit 1
fi
