#!/bin/bash
# dbxseries.sh TAG PACKDIR PLAYID "PLAY args" OUTDIR START INTERVAL COUNT [at:SEC:KEY ...]
# Like dbxgame.sh, but a series of window frames (series.sh): OUTDIR/s001.png ... and the game log OUTDIR/scummvm.log.
set -u
tag=$1; pack=$2; pid=$3; args=$4; out=$5; start=$6; int=$7; n=$8; shift 8
P7=~/work/tmp/p7; W=~/work/tmp/qt-dbx/$tag
rm -rf "${W:?}"; mkdir -p $W/c $out; cp -a ${STAGE:-~/work/tmp/qt-build/stage} $W/c/SCUMMVM
cat > $W/run.conf <<CONF
[sdl]
fullscreen = false
output = surface
showmenu = false
mapperfile = $P7/run-b8/han.map
[dosbox]
machine = svga_s3
memsize = 16
[cpu]
cputype = pentium
cycles = 60000
[sblaster]
sbtype = sb16
[autoexec]
mount c $W/c
mount d $pack
d:
C:\\SCUMMVM\\PLAY --install $pid
C:\\SCUMMVM\\PLAY $pid -d1 $args
exit
CONF
$P7/bin/series.sh x $W/run.conf $out $start $int $n "$@"
cp $W/c/SCUMMVM/scummvm.log $out/scummvm.log 2>/dev/null
