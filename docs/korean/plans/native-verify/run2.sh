#!/bin/bash
# run.sh GAME VARIANT(old|v3) TARGET GAMEID ENGINE RELPATH "steps" [key=value...]
set -u
G=$1; V=$2; T=$3; ID=$4; EN=$5; REL=$6; STEPS=$7; shift 7
R=$HOME/work/tmp/maps-v3-run; B=$HOME/work/tmp/spec/bin
RUN=$R/$G/run-$V; rm -rf $RUN; mkdir -p $RUN
P=$R/$G/$V.pack/$REL
{ echo "[scummvm]"; echo "autosave_period=0"; echo "screenshotpath=$RUN"; echo "subtitles=true"; echo
  echo "[$T]"; echo "engineid=$EN"; echo "gameid=$ID"; echo "path=$P"; echo "savepath=$RUN"; echo "language=ko"; echo "platform=pc"
  echo "extrapath=$R/data"; for kv in "$@"; do echo "$kv"; done; } > $RUN/run.ini
export SCALE=${SCALE:-1} DBG=${DBG:-1} WAIT=${WAIT:-12} XARGS="--debugflags=Korean"
BIN=${BIN:-$HOME/work/tmp/p6b-build/scummvm}
ok=0; for i in 1 2 3; do $B/sess.sh $RUN start $T $BIN >/dev/null && { ok=1; break; }; done; [ $ok = 1 ] || { echo START FAILED; exit 1; }
n=0
for s in $STEPS; do
  case "$s" in
    shot) n=$((n+1)); f=$($B/sess.sh $RUN shot | tail -1); mkdir -p $HOME/work/tmp/ko-screenshots; cp "$f" $HOME/work/tmp/ko-screenshots/maps-v3-$G-$V-$n.png; echo shot $n;;
    *) $B/sess.sh $RUN do $s;;
  esac
done
$B/sess.sh $RUN stop >/dev/null
grep -E 'Hi-res text' $RUN/run.log | head -12
