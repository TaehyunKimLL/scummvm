#!/bin/bash
# scan.sh GAME FROM TO : boot-param rooms, one shot each into scan/GAME-N.png
g=$1
for n in $(seq $2 $3); do
  printf 'sleep 7\nshot %s/scan/%s-%s.png\n' $HOME/work/tmp/deep $g $n > scan/$g-$n.txt
  XEXTRA="--boot-param=$n" SAVES=$HOME/work/tmp/deep/scan/sv-$g-$n timeout 60 ./ddrive.sh $g scan-$g-$n scan/$g-$n.txt >/dev/null 2>&1
  rm -rf $HOME/work/tmp/deep/scan-$g-$n
done
