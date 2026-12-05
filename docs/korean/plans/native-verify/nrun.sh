#!/bin/bash
# nrun.sh NEW|BASE GAME TAG "steps" [key=value...] : native run of the converted v3 pack; shots -> native-<game>-<TAG>-N.png
B=$1; G=$2; TAG=$3; ST=$4; shift 4
declare -A SPEC=( [camelot]="camelot camelot sci CAMELOT/GAMES/CAMELOT" [kq1]="kq1 kq1sci sci KQ1/GAMES/KQ1" [kq4]="kq4 kq4sci sci KQ4/GAMES/KQ4" [lb1]="lb1 laurabow sci LB1/GAMES/LB1" [lb2]="lb2 laurabow2 sci LB2/GAMES/LB2" [lsl1ega]="lsl1ega lsl1sci sci LSL1EGA/GAMES/LSL1EGA" [lsl1vga]="lsl1vga lsl1sci sci LSL1VGA/GAMES/LSL1VGA" [lsl2]="lsl2 lsl2 sci LSL2/GAMES/LSL2" [pq2]="pq2 pq2 sci PQ2/GAMES/PQ2" [qfg1]="qfg1 qfg1vga sci QFG1/GAMES/QFG1" [qfg1ega]="qfg1ega qfg1 sci QFG1EGA/GAMES/QFG1EGA" [qfg2]="qfg2 qfg2 sci QFG2/GAMES/QFG2" [sq4]="sq4 sq4 sci SQ4/GAMES/SQ4" [lsl1agi]="lsl1agi lsl1 agi LSL1AGI/GAMES/LSL1AGI" [mi1]="mi1ko monkey scumm MI1/GAMES/MI1KO extra=VGA" [mi2]="mi2ko monkey2 scumm MI2/GAMES/MI2" [mm]="mmko maniac scumm MM/GAMES/MMKO extra=V2" [zak]="zakko zak scumm ZAK/GAMES/ZAKKO extra=V2" [indy3]="i3ko indy3 scumm INDY3/GAMES/INDY3 extra=VGA" [indy4]="i4ko atlantis scumm INDY4/GAMES/INDY4" [loom]="loomko loom scumm LOOM/GAMES/LOOMKO extra=VGA" [dott]="dottko tentacle scumm DOTT/GAMES/DOTTKO extra=Floppy" )
set -- ${SPEC[$G]} "$@"; T=$1; ID=$2; EN=$3; REL=$4; shift 4
cd ~/work/tmp/maps-v3-run
[ $B = NEW ] && export BIN=$HOME/work/tmp/nat-build-new/scummvm || export BIN=$HOME/work/tmp/nat-build-base/scummvm
V=n$B$TAG
ln -sfn v3.pack $G/$V.pack
S=$HOME/work/tmp/ko-screenshots
for i in 1 2 3; do
  rm -f $S/maps-v3-$G-$V-1.png
  ./run2.sh $G $V $T $ID $EN $REL "$ST" "$@" > $HOME/work/tmp/spec/n-$G-$V.out 2>&1
  [ -f $S/maps-v3-$G-$V-1.png ] && break
done
for f in $S/maps-v3-$G-$V-*.png; do n=${f##*-}; cp $f $S/native-$G-$B$TAG-$n; done
cp $HOME/work/tmp/maps-v3-run/$G/run-$V/run.log $HOME/work/tmp/spec/n-$G-$V.log
