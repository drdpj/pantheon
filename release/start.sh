#!/bin/sh
# Starts Pantheon in QEMU, with the discs beside this. What you change on them is kept.
# QEMU can say where qemu-system-i386 is. Any options go to it too.
cd "$(dirname "$0")" || exit
exec "${QEMU:-qemu-system-i386}" -name Pantheon -m 256 -kernel pantheon.bin \
    -drive file=panos.dat,format=raw,if=ide -drive file=work.img,format=raw,if=ide \
    -drive file=own.img,format=raw,if=ide -drive file=pcc.img,format=raw,if=ide "$@"
