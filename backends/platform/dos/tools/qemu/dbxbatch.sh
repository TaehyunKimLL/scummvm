#!/bin/bash
# dbxbatch.sh OUTDIR STEPS... : dbxgame.sh for every game of games.tsv: SECS 55, then the given xdotool steps (e.g. Return sleep:25).
here="$(cd "$(dirname "$0")" && pwd)"
out=$1; shift; mkdir -p $out
grep -v '^#' $here/games.tsv | while IFS=$'\t' read -r g pack pid args eng; do
	echo "== $g"
	bash $here/dbxgame.sh $g ~/work/tmp/qt-packs/$g/$pack $pid "$args" $out/dbx-$g.png 55 "$@" </dev/null 2>&1 | tail -2
done
