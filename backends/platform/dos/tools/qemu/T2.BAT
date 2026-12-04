@echo off
emtrap > r_em1.txt
emtrap go >> r_em1.txt
set 387=N
emtrap >> r_em2.txt
emtrap go >> r_em2.txt
set 387=
type r_em1.txt
type r_em2.txt
