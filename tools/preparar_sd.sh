#!/usr/bin/env bash
# Prepara la microSD (con la imagen Linux Console de Terasic ya grabada) para el arranque
# autonomo del reproductor:
#   particion 1 (FAT) : reproductor.rbf y u-boot.scr: U-Boot configura la FPGA, deja la espera de
#                       autoarranque en 0 s y arranca el kernel sin mensajes
#   particion 2 (ext3): reproductor, iniciar.sh, servicio /etc/init.d/reproductor y canciones;
#                       los servicios de red, SSH, web y demostracion se mueven a
#                       /etc/rc-desactivados (no se borran)
# Las canciones que ya estaban en /home/root/musica pasan a /home/root/pruebas.
# Uso: sudo bash tools/preparar_sd.sh /dev/sdX <carpeta_con_wav>
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEV=${1:?dispositivo de la microSD, por ejemplo /dev/sdb}
MUS=${2:?carpeta con las canciones .wav}

[[ $EUID -eq 0 ]] || { echo "ejecutar con sudo" >&2; exit 1; }
[[ -b "$DEV" ]] || { echo "$DEV no es un dispositivo de bloques" >&2; exit 1; }
[[ "$(lsblk -dno RM "$DEV" | tr -d ' ')" == 1 ]] || { echo "$DEV no es removible: se cancela" >&2; exit 1; }
P1=${DEV}1; P2=${DEV}2
[[ -b ${DEV}p1 ]] && { P1=${DEV}p1; P2=${DEV}p2; }
[[ "$(blkid -o value -s TYPE "$P1" || true)" == vfat && "$(blkid -o value -s TYPE "$P2" || true)" == ext3 ]] \
    || { echo "$DEV no tiene la imagen de Terasic (particion 1 vfat y 2 ext3)" >&2; exit 1; }
BIN="$ROOT/sw/build-arm/reproductor"
RBF="$ROOT/fpga/quartus/output_files/reproductor.rbf"
[[ -x "$BIN" ]] || { echo "falta $BIN: ejecutar make -C sw arm" >&2; exit 1; }
[[ -f "$RBF" ]] || { echo "falta $RBF: ejecutar bash fpga/scripts/build_fpga.sh rbf" >&2; exit 1; }
command -v mkimage >/dev/null || { echo "falta mkimage: sudo apt install -y u-boot-tools" >&2; exit 1; }
mapfile -d '' WAVS < <(find "$MUS" -maxdepth 1 -type f -iname '*.wav' -print0 | sort -z)
(( ${#WAVS[@]} > 0 )) || { echo "no hay archivos .wav en $MUS" >&2; exit 1; }

for p in "$P1" "$P2"; do
    { findmnt -rno TARGET -S "$p" || true; } | while read -r m; do umount "$m"; done
done
TMP=$(mktemp -d)
trap 'umount "$TMP/fat" "$TMP/root" 2>/dev/null || true; rm -rf "$TMP"' EXIT
mkdir -p "$TMP/fat" "$TMP/root"
mount "$P1" "$TMP/fat"
mount "$P2" "$TMP/root"
R="$TMP/root"
H="$R/home/root"

mkimage -A arm -O linux -T script -C none -a 0 -e 0 -n reproductor \
    -d "$ROOT/sd/u-boot.cmd" "$TMP/fat/u-boot.scr" > /dev/null
cp "$RBF" "$TMP/fat/reproductor.rbf"

install -m 755 "$BIN" "$H/reproductor"
install -m 755 "$ROOT/sd/iniciar.sh" "$H/iniciar.sh"
install -m 755 "$ROOT/sd/reproductor.init" "$R/etc/init.d/reproductor"
ln -sfn ../init.d/reproductor "$R/etc/rc5.d/S95reproductor"

for s in rcS.d/S07bootlogd rcS.d/S40networking rcS.d/S43portmap rcS.d/S45mountnfs.sh \
         rc5.d/S09sshd rc5.d/S20syslog rc5.d/S70lighttpd rc5.d/S90gsrd_init.sh rc5.d/S99stop-bootlogd; do
    if [[ -L "$R/etc/$s" ]]; then
        mkdir -p "$R/etc/rc-desactivados/${s%/*}"
        mv "$R/etc/$s" "$R/etc/rc-desactivados/$s"
    fi
done

mkdir -p "$H/musica" "$H/pruebas"
declare -A NUEVA
for w in "${WAVS[@]}"; do NUEVA["$(basename "$w")"]=1; done
find "$H/musica" -maxdepth 1 -type f -iname '*.wav' -print0 | while IFS= read -r -d '' f; do
    if [[ -n "${NUEVA[$(basename "$f")]:-}" ]]; then rm -f "$f"; else mv -f "$f" "$H/pruebas/"; fi
done
for w in "${WAVS[@]}"; do
    install -m 644 "$w" "$H/musica/"
done
sync

echo "u-boot.scr: $(stat -c %s "$TMP/fat/u-boot.scr") bytes, reproductor.rbf: $(stat -c %s "$TMP/fat/reproductor.rbf") bytes"
echo "servicio: $(readlink "$R/etc/rc5.d/S95reproductor")"
echo "desactivados: $(cd "$R/etc/rc-desactivados" && find . -type l | sed 's|^\./||' | sort | tr '\n' ' ')"
echo "musica: $(find "$H/musica" -maxdepth 1 -iname '*.wav' | wc -l) canciones, $(du -sh "$H/musica" | cut -f1)"
df -h "$R" | tail -1
