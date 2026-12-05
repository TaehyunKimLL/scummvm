#!/bin/bash
# sess.sh RUNDIR CMD args...   persistent session (state in RUNDIR/.sess)
#  start TARGET [BIN]  : start Xvfb + scummvm (RUNDIR/run.ini must exist)
#  do step...          : steps as go1.sh (sleep:N type:T click:x,y keyname)
#  shot                : alt+s screenshot, prints new png path
#  stop
R=$1; C=$2; shift 2
S=$R/.sess
case $C in
start)
  T=$1; BIN=${2:-$HOME/work/tmp/p6b-build/scummvm}
  export SDL_AUDIODRIVER=dummy
  DISP=:$(( 400 + RANDOM % 300 ))
  Xvfb $DISP -screen 0 1600x1000x24 >/dev/null 2>&1 & XV=$!
  sleep 3
  DISPLAY=$DISP $BIN -c $R/run.ini --gfx-mode=${GFX:-surfacesdl} --scale-factor=${SCALE:-2} --no-aspect-ratio -d${DBG:-2} ${XARGS:-} $T > $R/run.log 2>&1 & G=$!
  sleep ${WAIT:-15}
  WID=$(DISPLAY=$DISP xdotool search --pid $G 2>/dev/null | tail -1)
  if [ -z "$WID" ] || ! kill -0 $G 2>/dev/null; then echo "START FAILED"; kill $G $XV 2>/dev/null; exit 1; fi
  DISPLAY=$DISP xdotool windowfocus $WID 2>/dev/null; DISPLAY=$DISP xdotool mousemove --window $WID 300 200
  echo "DISP=$DISP; G=$G; XV=$XV; WID=$WID" > $S; echo started $G;;
do)
  . $S
  for k in "$@"; do
    case "$k" in
      sleep:*) sleep ${k#sleep:};;
      type:*) DISPLAY=$DISP xdotool type --delay 150 "${k#type:}";;
      click:*) xy=${k#click:}; DISPLAY=$DISP xdotool mousemove --window $WID ${xy%,*} ${xy#*,} click 1;;
      rclick:*) xy=${k#rclick:}; DISPLAY=$DISP xdotool mousemove --window $WID ${xy%,*} ${xy#*,} click 3;;
      move:*) xy=${k#move:}; DISPLAY=$DISP xdotool mousemove --window $WID ${xy%,*} ${xy#*,}; sleep 0.3; DISPLAY=$DISP xdotool mousemove_relative 2 0;;
      *) DISPLAY=$DISP xdotool key --delay 100 "$k";;
    esac
  done;;
shot)
  . $S
  n=$(ls $R/scummvm-*.png 2>/dev/null | wc -l)
  for t in 1 2 3; do
    DISPLAY=$DISP xdotool key alt+s; sleep 3
    [ $(ls $R/scummvm-*.png 2>/dev/null | wc -l) -gt $n ] && break
  done
  ls $R/scummvm-*.png | sort | tail -1;;
stop)
  . $S; kill $G 2>/dev/null; sleep 1; kill $XV 2>/dev/null; echo stopped;;
esac
