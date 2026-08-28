#!/bin/sh
# Compila los catálogos de traducción: po/*.po -> locale/<lang>/LC_MESSAGES/transcriptor.mo
# Si msgfmt no está disponible, termina sin error (la app usa los msgid en español).
set -e

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
po_dir="$script_dir/../po"
locale_dir="$script_dir/../locale"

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
    echo "build-mo: msgfmt no encontrado; sin catálogos compilados (idioma base: español)."
    exit 0
fi

mkdir -p "$locale_dir"
n=0
for po in "$po_dir"/*.po; do
    [ -f "$po" ] || continue
    lang="$(basename "$po" .po)"
    dest="$locale_dir/$lang/LC_MESSAGES"
    mkdir -p "$dest"

    language="$(po_header_value Language "$po")"
    display_name="$(po_header_value X-Display-Name "$po")"
    direction="$(po_header_value X-Text-Direction "$po")"
    if [ "$language" != "$lang" ]; then
        echo "build-mo: Language no coincide con el nombre del archivo: $po"
        exit 1
    fi
    if [ -z "$display_name" ]; then
        echo "build-mo: falta X-Display-Name en $po"
        exit 1
    fi
    case "$direction" in
        ltr|rtl) ;;
        *)
            echo "build-mo: X-Text-Direction debe ser ltr o rtl en $po"
            exit 1
            ;;
    esac

    if msgfmt -o "$dest/transcriptor.mo" "$po"; then
        metadata_dir="$locale_dir/$lang"
        {
            printf '%s\n' '[language]'
            printf 'code=%s\n' "$language"
            printf 'name=%s\n' "$display_name"
            printf 'direction=%s\n' "$direction"
        } > "$metadata_dir/transcriptor.lang"
        n=$((n + 1))
    else
        echo "build-mo: error compilando $po"
        exit 1
    fi
done
echo "build-mo: $n catálogo(s) compilados en $locale_dir"
