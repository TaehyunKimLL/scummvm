#!/bin/bash
# dbxv3.sh TAG GAME START INTERVAL COUNT [at:SEC:KEY | at:SEC:type=TEXT ...]
# One game of games.tsv on DOSBox-X with the converted version 3 pack (PACKS/<game>/<PACK>, default ~/work/tmp/maps-v3-run/<game>/v3.pack) and the
# staged package STAGE (default ~/work/tmp/v3run-dos/stage), a PRIVATE conf (-conf only: nothing under ~/.config/dosbox-x is read or written),
# window frames every INTERVAL s from START s into OUT (default ~/work/tmp/dbx-v3/TAG): s001.png ..., plus scummvm.log and emu.log.
# Environment: CYCLES (60000), CPUTYPE (pentium), MEMSIZE (32), EXTRA (PLAY switches placed before the game id, e.g. --set=render_target=clut8),
#   DISP (X display number, default 600+hash of TAG), ARGS_OVERRIDE (replaces the games.tsv PLAY args).
set -u
tag=$1; game=$2; start=$3; int=$4; n=$5; shift 5
here="$(cd "$(dirname "$0")" && pwd)"
row=$(grep -v '^#' $here/games.tsv | awk -F'\t' -v g=$game '$1==g'); IFS=$'\t' read -r gg pack pid args eng <<< "$row"
[ -n "${ARGS_OVERRIDE:-}" ] && args=$ARGS_OVERRIDE
case "$args" in *" "*) pa="${args% *} ${EXTRA:-} ${args##* }";; *) pa="${EXTRA:-} $args";; esac
P7=~/work/tmp/p7; W=~/work/tmp/dbx-v3/work-$tag; OUT=${OUT:-~/work/tmp/dbx-v3/$tag}
packdir=${PACKS:-$HOME/work/tmp/maps-v3-run}/$game/v3.pack/$pack
rm -rf "${W:?}" "${OUT:?}"; mkdir -p $W/c $OUT; cp -a ${STAGE:-$HOME/work/tmp/v3run-dos/stage} $W/c/SCUMMVM
cat > $W/run.conf <<CONF
[sdl]
fullscreen = false
output = surface
showmenu = false
mapperfile = $P7/run-b8/han.map
[dosbox]
machine = svga_s3
memsize = ${MEMSIZE:-32}
[cpu]
cputype = ${CPUTYPE:-pentium}
core = normal
cycles = ${CYCLES:-60000}
[sblaster]
sbtype = sb16
[autoexec]
mount c $W/c
mount d $packdir
set BLASTER=A220 I5 D1 H5 T6
d:
C:\\SCUMMVM\\PLAY --install $pid
C:\\SCUMMVM\\PLAY $pid -d1 $pa
exit
CONF
DISP=:${DISP:-$(( 600 + $(echo $tag | cksum | cut -d' ' -f1) % 300 ))}
Xvfb $DISP -screen 0 1024x768x24 >/dev/null 2>&1 & XV=$!
sleep 2
DISPLAY=$DISP dosbox-x -conf "$W/run.conf" -nopromptfolder -fastlaunch > $OUT/emu.log 2>&1 & G=$!
T0=$(date +%s); sleep $start
WID=$(DISPLAY=$DISP xdotool search --pid $G 2>/dev/null | tail -n 1)
for i in $(seq 1 $n); do
  el=$(( $(date +%s) - T0 ))
  for st in "$@"; do
    case "$st" in at:*) t=${st#at:}; t=${t%%:*}; k=${st#at:*:}
      if [ "$t" -le "$el" ] && ! grep -qxF -- "$st" $W/done.txt 2>/dev/null; then
        echo "$st" >> $W/done.txt
        case "$k" in type=*) DISPLAY=$DISP xdotool type --delay 200 "${k#type=}";; click=*) xy=${k#click=}; DISPLAY=$DISP xdotool mousemove --window $WID ${xy%,*} ${xy#*,} click 1;; *) DISPLAY=$DISP xdotool key --delay 150 $k;; esac
      fi;; esac
  done
  DISPLAY=$DISP xwd -id $WID -silent > $OUT/s$(printf %03d $i).xwd 2>/dev/null
  ffmpeg -loglevel error -y -i $OUT/s$(printf %03d $i).xwd $OUT/s$(printf %03d $i).png; rm -f $OUT/s$(printf %03d $i).xwd
  echo "$i $(( $(date +%s) - T0 ))" >> $OUT/times.txt
  sleep $int
done
kill $G 2>/dev/null; sleep 1; kill -9 $G 2>/dev/null; kill $XV 2>/dev/null
cp $W/c/SCUMMVM/scummvm.log $OUT/scummvm.log 2>/dev/null || cp $W/c/SCUMMVM/SCUMMVM.LOG $OUT/scummvm.log 2>/dev/null
cp $W/d_out.txt $OUT/ 2>/dev/null; true
