#!/bin/bash
# fontdbx.sh GAME PACKDIR PLAYID TARGET LANGARGS ENTERAT CASE:TARGET[:extra] ... : the DOSBox-X side of fontbatch.sh
# (dbxseries.sh: 8 s, then a frame every 5 s, 14 frames, Enter at ENTERAT s; frames in ~/work/tmp/qt-dbx-ft/GAME-CASE-TARGET/).
here="$(cd "$(dirname "$0")" && pwd)"
game=$1; pack=$2; pid=$3; target=$4; lang=$5; enter=$6; shift 6
for c in "$@"; do
	IFS=: read -r case rt extra <<<"$c"
	echo "== $game $case $rt $extra"
	bash $here/dbxseries.sh $game-$case-$rt $pack $pid "$lang --set=hires_text_map=${MAPDIR-ko/}$case.MAP --set=render_target=$rt $extra $target" ~/work/tmp/qt-dbx-ft/$game-$case-$rt 8 5 14 at:$enter:Return </dev/null > /dev/null 2>&1
done
