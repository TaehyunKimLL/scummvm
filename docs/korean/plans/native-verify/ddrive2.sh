#!/bin/bash
# ddrive2.sh GAME TAG SCRIPTFILE [key=value...] : like ddrive.sh, self-contained, Xvfb on :90-:99 only, reaps only its own PIDs.
# env: BIN (default ~/work/tmp/nat-deep2/scummvm), XEXTRA (extra scummvm args), SAVES, WAIT (seconds before the first command, default 8),
#      STDINFIFO=1 (a --enable-text-console build: lines `stdin TEXT` go to the debugger),
#      SAVEFROM (a saves dir to copy into the run's save dir first)
# Interactive use: ddrive2.sh G TAG <(tail -n +1 -f $F) with commands appended to $F; `quit` ends the run. `burst N PREFIX`: N shots in one write.
# SCRIPTFILE lines: "sleep N" | any debug_cmd command | "#..." ; replies in ~/work/tmp/deep2/TAG/replies.txt
G=$1; TAG=$2; SC=$3; shift 3
declare -A SPEC=( [camelot]="camelot camelot sci CAMELOT/GAMES/CAMELOT" [kq1]="kq1 kq1sci sci KQ1/GAMES/KQ1" [kq4]="kq4 kq4sci sci KQ4/GAMES/KQ4" [lb1]="lb1 laurabow sci LB1/GAMES/LB1" [lb2]="lb2 laurabow2 sci LB2/GAMES/LB2" [lsl1ega]="lsl1ega lsl1sci sci LSL1EGA/GAMES/LSL1EGA" [lsl1vga]="lsl1vga lsl1sci sci LSL1VGA/GAMES/LSL1VGA" [lsl2]="lsl2 lsl2 sci LSL2/GAMES/LSL2" [pq2]="pq2 pq2 sci PQ2/GAMES/PQ2" [qfg1]="qfg1 qfg1vga sci QFG1/GAMES/QFG1" [qfg1ega]="qfg1ega qfg1 sci QFG1EGA/GAMES/QFG1EGA" [qfg2]="qfg2 qfg2 sci QFG2/GAMES/QFG2" [sq4]="sq4 sq4 sci SQ4/GAMES/SQ4" [lsl1agi]="lsl1agi lsl1 agi LSL1AGI/GAMES/LSL1AGI" [mi1]="mi1ko monkey scumm MI1/GAMES/MI1KO extra=VGA" [mi2]="mi2ko monkey2 scumm MI2/GAMES/MI2" [mm]="mmko maniac scumm MM/GAMES/MMKO extra=V2" [zak]="zakko zak scumm ZAK/GAMES/ZAKKO extra=V2" [indy3]="i3ko indy3 scumm INDY3/GAMES/INDY3 extra=VGA" [indy4]="i4ko atlantis scumm INDY4/GAMES/INDY4" [loom]="loomko loom scumm LOOM/GAMES/LOOMKO extra=VGA" [dott]="dottko tentacle scumm DOTT/GAMES/DOTTKO extra=Floppy" )
set -- ${SPEC[$G]} "$@"; T=$1; ID=$2; EN=$3; REL=$4; shift 4
R=$HOME/work/tmp/deep2/$TAG; rm -rf $R; mkdir -p $R
P=$HOME/work/tmp/maps-v3-run/$G/v3.pack/$REL
SAVES=${SAVES:-$R/saves}; mkdir -p $SAVES; [ -n "$SAVEFROM" ] && cp -r $SAVEFROM/. $SAVES/
{ echo "[scummvm]"; echo "autosave_period=0"; echo; echo "[$T]"; echo "engineid=$EN"; echo "gameid=$ID"; echo "path=$P"; echo "savepath=$SAVES"; echo "language=ko"; echo "platform=pc"
  echo "extrapath=$HOME/work/tmp/maps-v3-run/data"; echo "debug_cmd=$R/cmd"; for kv in "$@"; do echo "$kv"; done; } > $R/run.ini
BIN=${BIN:-$HOME/work/tmp/nat-deep2/scummvm}
export SDL_AUDIODRIVER=dummy
if [ -n "$STDINFIFO" ]; then mkfifo $R/stdin; exec 3<>$R/stdin; fi
XV=; GP=
reap() { [ -n "$GP" ] && { kill -- -$GP 2>/dev/null; sleep 1; kill -9 -- -$GP 2>/dev/null; }; [ -n "$XV" ] && kill $XV 2>/dev/null; GP=; XV=; }
trap reap EXIT
# start the engine; the SDL surface backend sometimes dies at start with CLUT8 ("SDL_BlitSurface failed", a race that predates this work):
# probe with `echo` and restart up to 5 times
up=0
for try in 1 2 3 4 5; do
  DISP=; for d in $(seq 90 99); do [ -e /tmp/.X11-unix/X$d ] || [ -e /tmp/.X$d-lock ] || { DISP=:$d; break; }; done
  [ -n "$DISP" ] || { echo NO FREE DISPLAY; exit 1; }
  Xvfb $DISP -screen 0 1600x1000x24 >/dev/null 2>&1 & XV=$!
  sleep 2
  : > $R/cmd.out
  IN=/dev/null; [ -n "$STDINFIFO" ] && IN=$R/stdin
  DISPLAY=$DISP setsid $BIN -c $R/run.ini --gfx-mode=surfacesdl --scale-factor=1 --no-aspect-ratio -d1 --debugflags=Korean ${XEXTRA:-} $T < $IN > $R/run.log 2>&1 & GP=$!
  sleep ${WAIT:-8}
  if kill -0 $GP 2>/dev/null && ! grep -q 'SDL_BlitSurface failed' $R/run.log; then
    for i in $(seq 1 300); do [ -p $R/cmd ] && break; sleep 0.2; done   # the engine creates the FIFO at its first poll (a debug SCI build needs a while)
    echo "echo up" > $R/cmd
    for i in $(seq 1 50); do grep -q '^up' $R/cmd.out && { up=1; break; }; sleep 0.2; done
  fi
  [ $up = 1 ] && break
  echo "start try $try failed"; reap
done
[ $up = 1 ] || { echo "ENGINE DID NOT START"; tail -3 $R/run.log; exit 1; }
n=1
while IFS= read -r line; do
  case "$line" in
    ""|"#"*) ;;
    "sleep "*) sleep ${line#sleep };;
    "quit") break;;
    "burst "*) set -- ${line#burst }; BN=$1; BP=$2   # burst N PREFIX: N `shot PREFIX-i.png` lines in ONE write (about one per engine poll: catches a short effect)
       for i in $(seq 0 $((BN-1))); do echo "shot $BP-$i.png"; done > $R/cmd; n=$((n+BN))
       for i in $(seq 1 $((BN*10+50))); do [ $(wc -l < $R/cmd.out) -ge $n ] && break; sleep 0.2; done;;
    "stdin "*) echo "${line#stdin }" > $R/stdin;;   # a line for the engine's stdin (STDINFIFO=1: the debugger prompt)
    *) kill -0 $GP 2>/dev/null || { echo "ENGINE GONE at: $line"; break; }
       echo "$line" > $R/cmd; n=$((n+1)); for i in $(seq 1 150); do [ $(wc -l < $R/cmd.out) -ge $n ] && break; sleep 0.2; done;;
  esac
done < $SC
cp $R/cmd.out $R/replies.txt; echo "replies:"; head -n 40 $R/cmd.out
