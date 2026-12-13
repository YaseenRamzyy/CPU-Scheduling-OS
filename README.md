# CPU Scheduling Policies - Lab 6
================================

Files
-----
lab6.cpp  - the whole simulator (C++11, STL only)
Makefile  - builds the binary "lab6"
README    - this file

Compile
-------
    make          # produces ./lab6
    make clean    # removes the binary

Run
---
Input comes from stdin, output goes to stdout:

    ./lab6 < 01a-input.txt
    cat 01a-input.txt | ./lab6 | diff 01a-output.txt -

Input format
------------
    line 1: "trace" (timeline like Fig. 9.5) or "stats" (table like Table 9.5)
    line 2: comma-separated policies: 1 FCFS, 2-q RR, 3 SPN, 4 SRT, 5 HRRN,
            6 FB-1, 7 FB-2i, 8-q Aging
    line 3: last instant of the simulation / timeline
    line 4: number of processes
    rest  : name,arrival,service   (name,arrival,priority for policy 8)

How it works
------------
Each policy is simulated one time unit at a time and fills an array
run[t] = process running during [t,t+1) (or -1 = idle). The trace and stats
outputs are then derived from that array only.

 FCFS  : non-preemptive, earliest arrival first.
 RR-q  : one FIFO queue, quantum q.
 SPN   : non-preemptive, shortest service time first.
 SRT   : preemptive, smallest remaining time; on a tie the running process keeps the CPU.
 HRRN  : non-preemptive, highest (wait+service)/service when the CPU is free.
 FB-1  : feedback queues, every level has quantum 1.
 FB-2i : feedback queues, level i has quantum 2^i.
 Aging : scheduler runs every q ticks; current process gets its initial
         priority back, ready processes get +1, highest priority runs.

Tie-breaking / assumptions
--------------------------
 * A process arriving at the same instant another is preempted is queued
   BEFORE the preempted process (RR, FB).
 * In feedback, a process whose quantum expires is demoted one level only if
   some other process is waiting; if it is alone it stays on its level.
 * Aging: ties go to the process waiting longest in the ready list; the
   previously running process is put at the back of the list.
 * Ties in SPN/HRRN/FCFS go to the earlier arrival.
 * A blank line separates consecutive policies in the output.Scheduling-OS
