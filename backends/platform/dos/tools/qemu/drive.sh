#!/bin/bash
# drive.sh CPU TAG "DOS command" [wait]
cd ${QBASE:-~/work/tmp/dos-test-qemu}
cpu=$1; tag=$2; cmd=$3; wait=${4:-60}; shift 4 2>/dev/null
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
python3 shot.py keys "$cmd\n"; sleep $wait
python3 shot.py shot work/$tag-end.png
