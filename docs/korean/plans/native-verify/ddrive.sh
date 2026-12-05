#!/bin/bash
# ddrive.sh GAME TAG SCRIPTFILE [key=value...] : native build with debug_cmd; SCRIPTFILE lines: "sleep N" | "wait N" (reply count) | any debug_cmd command
# GAME as in nrun.sh; screenshots (shot PATH) are written by the engine itself; replies in deep/<TAG>/cmd.out
G=$1; TAG=$2; SC=$3; shift 3
declare -A SPEC=( [camelot]="camelot camelot sci CAMELOT/GAMES/CAMELOT" [kq1]="kq1 kq1sci sci KQ1/GAMES/KQ1" [kq4]="kq4 kq4sci sci KQ4/GAMES/KQ4" [lb1]="lb1 laurabow sci LB1/GAMES/LB1" [lb2]="lb2 laurabow2 sci LB2/GAMES/LB2" [lsl1ega]="lsl1ega lsl1sci sci LSL1EGA/GAMES/LSL1EGA" [lsl1vga]="lsl1vga lsl1sci sci LSL1VGA/GAMES/LSL1VGA" [lsl2]="lsl2 lsl2 sci LSL2/GAMES/LSL2" [pq2]="pq2 pq2 sci PQ2/GAMES/PQ2" [qfg1]="qfg1 qfg1vga sci QFG1/GAMES/QFG1" [qfg1ega]="qfg1ega qfg1 sci QFG1EGA/GAMES/QFG1EGA" [qfg2]="qfg2 qfg2 sci QFG2/GAMES/QFG2" [sq4]="sq4 sq4 sci SQ4/GAMES/SQ4" [lsl1agi]="lsl1agi lsl1 agi LSL1AGI/GAMES/LSL1AGI" [mi1]="mi1ko monkey scumm MI1/GAMES/MI1KO extra=VGA" [mi2]="mi2ko monkey2 scumm MI2/GAMES/MI2" [mm]="mmko maniac scumm MM/GAMES/MMKO extra=V2" [zak]="zakko zak scumm ZAK/GAMES/ZAKKO extra=V2" [indy3]="i3ko indy3 scumm INDY3/GAMES/INDY3 extra=VGA" [indy4]="i4ko atlantis scumm INDY4/GAMES/INDY4" [loom]="loomko loom scumm LOOM/GAMES/LOOMKO extra=VGA" [dott]="dottko tentacle scumm DOTT/GAMES/DOTTKO extra=Floppy" )
set -- ${SPEC[$G]} "$@"; T=$1; ID=$2; EN=$3; REL=$4; shift 4
R=$HOME/work/tmp/deep/$TAG; rm -rf $R; mkdir -p $R
P=$HOME/work/tmp/maps-v3-run/$G/v3.pack/$REL
SAVES=${SAVES:-$R/saves}; mkdir -p $SAVES
{ echo "[scummvm]"; echo "autosave_period=0"; echo; echo "[$T]"; echo "engineid=$EN"; echo "gameid=$ID"; echo "path=$P"; echo "savepath=$SAVES"; echo "language=ko"; echo "platform=pc"
  echo "extrapath=$HOME/work/tmp/maps-v3-run/data"; echo "debug_cmd=$R/cmd"; for kv in "$@"; do echo "$kv"; done; } > $R/run.ini
export SCALE=1 DBG=1 WAIT=${WAIT:-10} XARGS="--debugflags=Korean ${XEXTRA:-}"
B=$HOME/work/tmp/spec/bin; BIN=$HOME/work/tmp/nat-deep/scummvm
ok=0; for i in 1 2 3; do $B/sess.sh $R start $T $BIN >/dev/null && { ok=1; break; }; done; [ $ok = 1 ] || { echo START FAILED; exit 1; }
: > $R/cmd.out
sleep 2
n=0
while IFS= read -r line; do
  case "$line" in
    ""|"#"*) ;;
    "sleep "*) sleep ${line#sleep };;
    *) echo "$line" > $R/cmd; n=$((n+1)); for i in $(seq 1 100); do [ $(wc -l < $R/cmd.out) -ge $n ] && break; sleep 0.2; done;;
  esac
done < $SC
$B/sess.sh $R stop >/dev/null
cp $R/cmd.out $R/replies.txt; echo "replies:"; cat $R/cmd.out | head -n 40
