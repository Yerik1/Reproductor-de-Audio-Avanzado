#!/usr/bin/env bash
# Prepara las canciones de la demostracion a partir de un .zip o una carpeta: las dos ultimas
# (en orden alfabetico) a 8 kHz mono, las dos anteriores a 16 kHz estereo y el resto a
# 44,1 kHz estereo, para cubrir las tres frecuencias que pide el enunciado con musica real.
# Uso: bash tools/preparar_canciones.sh <canciones.zip|carpeta> <dir_salida>
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC=${1:?canciones.zip o carpeta}
OUT=${2:?dir_salida}
command -v ffmpeg >/dev/null || { echo "falta ffmpeg: sudo apt install -y ffmpeg" >&2; exit 1; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
if [[ -f "$SRC" ]]; then
    unzip -q "$SRC" -d "$TMP/zip"
    SRC="$TMP/zip"
fi

mapfile -d '' FILES < <(find "$SRC" -type f \( -iname '*.mp3' -o -iname '*.flac' -o -iname '*.m4a' \
    -o -iname '*.ogg' -o -iname '*.wav' \) ! -path '*/__MACOSX/*' -print0 | sort -z)
N=${#FILES[@]}
(( N > 0 )) || { echo "no se encontraron canciones en $1" >&2; exit 1; }
(( N >= 10 )) || echo "aviso: hay $N canciones; el enunciado pide al menos 10" >&2

mkdir -p "$TMP/44" "$TMP/16" "$TMP/8"
for i in "${!FILES[@]}"; do
    g=44
    if (( N >= 5 )); then
        (( i >= N - 2 )) && g=8
        (( i >= N - 4 && i < N - 2 )) && g=16
    fi
    ln -s "${FILES[$i]}" "$TMP/$g/$(printf '%03d' "$i")_$(basename "${FILES[$i]}")"
done

if [[ -d "$OUT" && -n "$(ls -A "$OUT")" ]]; then
    echo "la carpeta de salida $OUT debe estar vacia o no existir" >&2
    exit 1
fi
mkdir -p "$OUT"
bash "$ROOT/tools/prepare_music.sh" "$TMP/44" "$OUT" 44100 2
bash "$ROOT/tools/prepare_music.sh" "$TMP/16" "$OUT" 16000 2
bash "$ROOT/tools/prepare_music.sh" "$TMP/8"  "$OUT" 8000 1
echo "$(find "$OUT" -iname '*.wav' | wc -l) canciones, $(du -sh "$OUT" | cut -f1) en $OUT"
