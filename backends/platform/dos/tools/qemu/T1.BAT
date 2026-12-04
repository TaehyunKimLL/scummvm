@echo off
cpuid > r_cpuid.txt
mmxb %1 2 r_mmxb.txt
set 387=N
mmxb %1n 2 r_mmxbn.txt
set 387=
type r_cpuid.txt
type r_mmxb.txt
type r_mmxbn.txt
