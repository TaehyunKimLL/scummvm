#!/bin/bash
# boot.sh CPU TAG [qemu args]: FreeDOS 1.4 up to the D: prompt (the share given by $SHARE, default share), screen cleared.
# Then: python3 shot.py keys 'CMD\n' / shot.py shot work/X.png / shot.py raw sendkey ret / shot.py raw quit.
cd ${QBASE:-~/work/tmp/dos-test-qemu}
cpu=$1; tag=$2; shift 2
[ -f work/qemu.pid ] && kill $(cat work/qemu.pid) 2>/dev/null; sleep 1
cp fd14/FD14LITE.img work/c.img
setsid nohup ./run-qemu.sh "$cpu" "$@" >work/qemu-$tag.log 2>&1 &
sleep 5
python3 waitscr.py refs/ref-lang2.png 90 || exit 1
python3 shot.py raw sendkey ret >/dev/null
python3 waitscr.py refs/ref-welcome.png 30 || exit 1
python3 shot.py raw sendkey down >/dev/null; python3 shot.py raw sendkey ret >/dev/null
sleep 5
python3 shot.py keys 'd:\n'; sleep 1
python3 shot.py keys "cls\n"
