#!/bin/bash
# qtbatch.sh CPU STEPS [game ...]: qtgame.py for every game of games.tsv (or the named ones), one after the other.
here="$(cd "$(dirname "$0")" && pwd)"
cpu=$1; steps=$2; shift 2
grep -v '^#' $here/games.tsv | while IFS=$'\t' read -r g pack pid args eng; do
	if [ $# -gt 0 ] && ! printf '%s\n' "$@" | grep -qx "$g"; then continue; fi
	echo "== $g $cpu"
	python3 $here/qtgame.py $g ~/work/tmp/qt-packs/$g/$pack $pid $cpu "$args" "$steps" 2>&1 | tail -3
done
