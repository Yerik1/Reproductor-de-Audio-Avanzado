#!/bin/sh
# Arranque autonomo del reproductor en el HPS (lo lanza /etc/init.d/reproductor).
# Espera a que U-Boot haya configurado la FPGA (reproductor.rbf), habilita el puente HPS-FPGA liviano
# y mantiene el reproductor en ejecucion: si termina con error se vuelve a lanzar.
DIR=/home/root
ESTADO=/sys/class/fpga/fpga0/status
PUENTE=/sys/class/fpga-bridge/lwhps2fpga/enable

n=0
while [ "$(cat $ESTADO 2>/dev/null)" != "user mode" ]; do
    n=$((n + 1))
    if [ $n -gt 50 ]; then
        echo "reproductor: la FPGA no esta configurada (falta reproductor.rbf en la particion FAT o MSEL distinto de 01010)"
        exit 1
    fi
    usleep 100000
done
echo 1 > $PUENTE

while true; do
    $DIR/reproductor -d $DIR/musica && break
    echo "reproductor: termino con error, se reinicia en 2 s"
    sleep 2
done
