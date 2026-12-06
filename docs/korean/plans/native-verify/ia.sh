#!/bin/bash
# ia.sh start GAME TAG [kv...] (env BIN, STDINFIFO) | send TAG lines... | stop TAG
C=$1; shift
N=$HOME/work/scummvm-2026.4-korean-deep2/docs/korean/plans/native-verify
D=$HOME/work/tmp/deep2
case $C in
start) G=$1; T=$2; shift 2; F=$D/$T.in; : > $F
  BIN=${BIN:-$HOME/work/tmp/nat-deep4/scummvm} nohup $N/ddrive2.sh $G $T <(tail -n +1 -f $F) "$@" > $D/$T.out 2>&1 &
  echo $! > $D/$T.pid;;
send) T=$1; shift; for l in "$@"; do echo "$l" >> $D/$T.in; done;;
stop) T=$1; echo quit >> $D/$T.in;;
esac
