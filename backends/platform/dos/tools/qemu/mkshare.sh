#!/bin/bash
# mkshare.sh GAME PACKDIR: ~/work/tmp/dos-test-qemu/share-GAME = SCUMMVM (a copy of the staged engine package, $STAGE) +
# the pack folder PACKDIR (a copy) under its own name. The game folder GAMES\ID is made by PLAY --install.
set -e
game=$1; pack=$2
base=${QBASE:-$HOME/work/tmp/dos-test-qemu}; s=$base/share-$game
rm -rf "${s:?}"; mkdir -p $s
cp -a ${STAGE:-~/work/tmp/qt-build/stage} $s/SCUMMVM
cp -a "$pack" $s/
echo "$s"
