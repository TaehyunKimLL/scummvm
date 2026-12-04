#!/bin/bash
# usage: run-qemu.sh CPU [extra qemu args...]  (monitor socket: work/mon.sock)
cpu=${1:-pentium2}; shift
cd ${QBASE:-~/work/tmp/dos-test-qemu}
share=${SHARE:-share}	# a game run uses its own folder (mkshare.sh)
rm -f work/mon.sock
exec qemu-system-i386 -pidfile work/qemu.pid -machine pc -cpu "$cpu" -m 64 -display none -monitor unix:work/mon.sock,server,nowait \
  -drive file=work/c.img,format=raw,if=ide,index=0 \
  -drive file=fat:rw:$share,format=raw,if=ide,index=1 \
  -audiodev none,id=a0 -device sb16,iobase=0x220,irq=5,dma=1,audiodev=a0 -vga std -boot c "$@"
