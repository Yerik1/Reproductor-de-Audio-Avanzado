#!/usr/bin/env bash
# Convierte canciones (mp3, flac, m4a, ogg, wav) a WAV PCM 16 bits conservando titulo, artista
# y album como LIST/INFO; si el archivo no trae titulo se usa su nombre. Los archivos se numeran
# en orden alfabetico a continuacion de los que ya existan en la salida.
# Uso: bash tools/prepare_music.sh <dir_entrada> <dir_salida> [frecuencia_Hz] [canales]
set -euo pipefail
IN=${1:?dir_entrada}
OUT=${2:?dir_salida}
RATE=${3:-44100}
CH=${4:-2}
mkdir -p "$OUT"
n=$(find "$OUT" -maxdepth 1 -iname '*.wav' | wc -l)

nombre() {
    printf '%s' "$1" | LC_ALL=C.UTF-8 iconv -f utf-8 -t ascii//TRANSLIT 2>/dev/null \
        | tr -c 'A-Za-z0-9' '_' | tr -s '_' | sed 's/^_//; s/_$//' | cut -c1-40
}

find -L "$IN" -maxdepth 1 -type f \( -iname '*.mp3' -o -iname '*.flac' -o -iname '*.m4a' \
    -o -iname '*.ogg' -o -iname '*.wav' \) -print0 | sort -z |
while IFS= read -r -d '' f; do
    n=$((n + 1))
    base=$(basename "$(readlink -f "$f")")
    base=${base%.*}
    dst=$(printf '%s/%02d_%s_%dk.wav' "$OUT" "$n" "$(nombre "$base")" $((RATE / 1000)))
    title=$(ffprobe -v error -show_entries format_tags=title -of default=nw=1:nk=1 "$f" | head -n1)
    meta=()
    [[ -n "$title" ]] || meta=(-metadata "title=$base")
    ffmpeg -nostdin -loglevel error -y -i "$f" -vn -map_metadata 0 "${meta[@]}" \
        -ac "$CH" -ar "$RATE" -c:a pcm_s16le "$dst"
    echo "$dst"
done
