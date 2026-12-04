#!/bin/bash
# dbxgame.sh GAME PACKDIR PLAYID "PLAY args" OUTPNG SECS [xdotool steps as in ~/work/tmp/p7/bin/dosrun.sh]
# The same game on DOSBox-X (pentium, 16 MB, svga_s3, SB16) with the staged package (c:\SCUMMVM, copied) and the pack on d:.
set -u
game=$1; pack=$2; pid=$3; args=$4; png=$5; secs=$6; shift 6
P7=~/work/tmp/p7; W=~/work/tmp/qt-dbx/$game
rm -rf "${W:?}"; mkdir -p $W/c; cp -a ${STAGE:-~/work/tmp/qt-build/stage} $W/c/SCUMMVM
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
$P7/bin/dosrun.sh x $W/run.conf $png $secs "$@"
cp $W/c/SCUMMVM/scummvm.log "${png%.png}.log" 2>/dev/null || cp $W/c/SCUMMVM/SCUMMVM.LOG "${png%.png}.log" 2>/dev/null
