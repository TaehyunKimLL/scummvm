#!/bin/bash
# fontbatch.sh ENGINEGAME PACKDIR PLAYID TARGET LANGARGS "STEPS" CASE:TARGET[:extra --set args] ...
# One QEMU run per CASE:TARGET (a map of mkfontmaps.py selected by hires_text_map=ko/CASE.MAP and render_target=TARGET).
here="$(cd "$(dirname "$0")" && pwd)"
game=$1; pack=$2; pid=$3; target=$4; lang=$5; steps=$6; shift 6
for c in "$@"; do
	IFS=: read -r case rt extra <<<"$c"
	echo "== $game $case $rt $extra"
	python3 $here/qtgame.py $game-$case-$rt $pack $pid pentium2 "$lang --set=hires_text_map=${MAPDIR-ko/}$case.MAP --set=render_target=$rt $extra $target" "$steps" 2>&1 | tail -3
done
