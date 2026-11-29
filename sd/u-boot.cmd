if test "${bootdelay}" != "0"; then setenv bootdelay 0; saveenv; fi
if fatload mmc 0:1 0x3000000 reproductor.rbf; then fpga load 0 0x3000000 ${filesize}; fi
setenv mmcboot 'setenv bootargs console=ttyS0,115200 root=${mmcroot} rw rootwait quiet; bootz ${loadaddr} - ${fdtaddr}'
