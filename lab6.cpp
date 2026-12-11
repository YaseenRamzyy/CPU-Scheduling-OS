// lab6.cpp - CPU scheduling simulator
//
// Policies: 1 FCFS | 2-q RR | 3 SPN | 4 SRT | 5 HRRN | 6 FB-1 | 7 FB-2i | 8-q Aging
//
// MAIN IDEA
// Every policy is simulated one time unit ("tick") at a time. A policy fills
// the array  run[]  where  run[t] = index of the process on the CPU during
// tick t  (or -1 if the CPU is idle). Printing (trace / stats) only reads run[].

#include <iostream>
#include <string>
#include <vector>
#include <queue>
#include <cstdio>
#include <cstdlib>
using namespace std;

const int MAX_TICKS = 1000;      // upper limit on the simulation length

// ---------------- Global data (filled by main) ----------------
int n;                           // number of processes
int lastTime;                    // last instant to show
int horizon;                     // number of ticks we simulate
char name[100];                  // name[i]    : process name
int arrival[100];                // arrival[i] : arrival time
int service[100];                // service[i] : service time (policies 1-7)
int priority[100];               // priority[i]: initial priority (policy 8)
int run[MAX_TICKS];              // run[t]     : process running at tick t, -1 = idle

// =====================================================================
// 1) FCFS, SPN, HRRN  (non-preemptive: a process runs until it finishes)
// =====================================================================

// Among processes that arrived and are not finished, choose the best one.
// Ties go to the process that comes first in the input (lowest index).
int pickBest(int policy, int t, int remaining[]) {
    int best = -1;
    double bestScore = 0;
    for (int i = 0; i < n; i++) {
        if (arrival[i] > t || remaining[i] == 0) continue;   // not ready
        double score;                                        // bigger = better
        if (policy == 1)                                     // FCFS: earliest arrival
            score = -arrival[i];
        else if (policy == 3)                                // SPN: shortest service
            score = -service[i];
        else                                                 // HRRN: response ratio
            score = (double)(t - arrival[i] + service[i]) / service[i];
        if (best == -1 || score > bestScore + 1e-9) {
            best = i;
            bestScore = score;
        }
    }
    return best;
}

void simulateNonPreemptive(int policy) {
    int remaining[100];
    for (int i = 0; i < n; i++) remaining[i] = service[i];

    int current = -1;                          // -1 means CPU is free
    for (int t = 0; t < horizon; t++) {
        if (current == -1)                     // CPU free: choose next process
            current = pickBest(policy, t, remaining);
        run[t] = current;
        if (current != -1) {
            remaining[current]--;
            if (remaining[current] == 0) current = -1;   // finished
        }
    }
}

// =====================================================================
// 2) SRT (preemptive: always run the smallest remaining time)
// =====================================================================
void simulateSRT() {
    int remaining[100];
    for (int i = 0; i < n; i++) remaining[i] = service[i];

    int current = -1;
    for (int t = 0; t < horizon; t++) {
        // Start with the running process so it wins ties
        int best = current;
        if (best != -1 && remaining[best] == 0) best = -1;
        for (int i = 0; i < n; i++) {
            if (arrival[i] > t || remaining[i] == 0) continue;
            if (best == -1 || remaining[i] < remaining[best]) best = i;
        }
        current = best;
        run[t] = current;
        if (current != -1) remaining[current]--;
    }
}

// =====================================================================
// 3) RR, FB-1, FB-2i (queues)
//    RR   : one queue, quantum q
//    FB-1 : several queues (levels), quantum 1 at every level
//    FB-2i: several queues, quantum 2^level (1, 2, 4, ...)
//    New processes always start in level 0.
//    A process that used its whole quantum goes down one level (FB only,
//    and only if somebody else is waiting) and joins the back of that queue.
//    A process arriving at the same moment as a preemption is queued FIRST.
// =====================================================================
const int MAX_LEVELS = 20;

// Quantum of a given level
int quantumOf(int policy, int q, int level) {
    if (policy == 2) return q;          // RR
    if (policy == 6) return 1;          // FB-1
    return 1 << level;                  // FB-2i : 2^level
}

// Put in queue 0 every process that arrives exactly at time t
void addArrivals(queue<int> levels[], int t) {
    for (int i = 0; i < n; i++)
        if (arrival[i] == t) levels[0].push(i);
}

void simulateQueues(int policy, int q) {
    int numLevels = (policy == 2) ? 1 : MAX_LEVELS;
    queue<int> levels[MAX_LEVELS];
    int remaining[100];
    for (int i = 0; i < n; i++) remaining[i] = service[i];

    int current = -1;       // process on the CPU (-1 = none)
    int level = 0;          // level the current process was taken from
    int used = 0;           // ticks the current process has run in this turn

    addArrivals(levels, 0);
    for (int t = 0; t < horizon; t++) {
        // If the CPU is free, take the first process of the highest non-empty level
        if (current == -1) {
            for (int l = 0; l < numLevels; l++) {
                if (!levels[l].empty()) {
                    current = levels[l].front();
                    levels[l].pop();
                    level = l;
                    used = 0;
                    break;
                }
            }
        }

        // Run it for one tick
        run[t] = current;
        if (current != -1) {
            remaining[current]--;
            used++;
        }

        // Processes arriving at t+1 are queued BEFORE the preempted process
        addArrivals(levels, t + 1);

        if (current == -1) continue;

        if (remaining[current] == 0) {
            current = -1;                                   // finished
        } else if (used >= quantumOf(policy, q, level)) {   // quantum over
            int newLevel = 0;                               // RR stays in queue 0
            if (policy != 2) {
                bool someoneWaiting = false;
                for (int l = 0; l < numLevels; l++)
                    if (!levels[l].empty()) someoneWaiting = true;
                if (someoneWaiting && level < numLevels - 1) newLevel = level + 1;
                else newLevel = level;                      // alone: stay
            }
            levels[newLevel].push(current);
            current = -1;
        }
    }
}

// =====================================================================
// 4) Aging
//    The scheduler is called every q ticks. Each call:
//      a) the current process gets its INITIAL priority back
//      b) every READY process (not the current one) gets priority + 1
//      c) the highest priority runs; on a tie, the process that has been
//         in the ready list the longest wins
//    The process that was running goes to the back of the ready list.
// =====================================================================
void simulateAging(int q) {
    int prio[100];
    for (int i = 0; i < n; i++) prio[i] = priority[i];

    vector<int> ready;          // ready list, oldest first
    bool added[100];
    for (int i = 0; i < n; i++) added[i] = false;

    int current = -1;
    for (int t = 0; t < horizon; t += q) {
        // Newly arrived processes join the ready list
        for (int i = 0; i < n; i++) {
            if (!added[i] && arrival[i] <= t) {
                ready.push_back(i);
                added[i] = true;
            }
        }
        // b) age every ready process
        for (int k = 0; k < (int)ready.size(); k++) prio[ready[k]]++;
        // a) current process: reset priority, then it goes back to the ready list
        if (current != -1) {
            prio[current] = priority[current];
            ready.push_back(current);
        }
        // c) choose the highest priority (first one wins ties)
        int bestPos = -1;
        for (int k = 0; k < (int)ready.size(); k++)
            if (bestPos == -1 || prio[ready[k]] > prio[ready[bestPos]]) bestPos = k;

        if (bestPos == -1) {
            current = -1;                       // nobody to run
        } else {
            current = ready[bestPos];
            ready.erase(ready.begin() + bestPos);
        }
        // The chosen process runs for q ticks
        for (int k = t; k < t + q && k < horizon; k++) run[k] = current;
    }
}

// =====================================================================
// Output
// =====================================================================

// Name of a policy as printed in the output
string policyName(int policy, int q) {
    if (policy == 1) return "FCFS";
    if (policy == 2) return "RR-" + to_string(q);
    if (policy == 3) return "SPN";
    if (policy == 4) return "SRT";
    if (policy == 5) return "HRRN";
    if (policy == 6) return "FB-1";
    if (policy == 7) return "FB-2i";
    return "Aging";
}

// finish[i] = (last tick where process i ran) + 1
// finished[i] = true if process i received all its service time
void computeFinish(int finish[], bool finished[], bool isAging) {
    int received[100];
    for (int i = 0; i < n; i++) { finish[i] = 0; received[i] = 0; }
    for (int t = 0; t < horizon; t++) {
        if (run[t] != -1) {
            finish[run[t]] = t + 1;
            received[run[t]]++;
        }
    }
    for (int i = 0; i < n; i++)
        finished[i] = (!isAging && received[i] >= service[i]);
}

// Timeline:  *  running   .  waiting   (space)  not arrived yet / finished
void printTrace(string title, bool isAging) {
    int finish[100];
    bool finished[100];
    computeFinish(finish, finished, isAging);

    // Header line and dashed line
    printf("%-6s", title.c_str());
    for (int t = 0; t <= lastTime; t++) printf("%d ", t % 10);
    printf("\n");
    string dashes(6 + 2 * (lastTime + 1), '-');
    printf("%s\n", dashes.c_str());

    // One line per process
    for (int i = 0; i < n; i++) {
        printf("%-6c|", name[i]);
        for (int t = 0; t < lastTime; t++) {
            char c = ' ';
            if (run[t] == i)
                c = '*';
            else if (t >= arrival[i] && !(finished[i] && t >= finish[i]))
                c = '.';
            printf("%c|", c);
        }
        printf(" \n");
    }
    printf("%s\n", dashes.c_str());
}

// Statistics table (like Table 9.5 of the textbook)
void printStats(string title, bool isAging) {
    int finish[100];
    bool finished[100];
    computeFinish(finish, finished, isAging);

    int turnaround[100];
    double normTurn[100];
    double meanTurn = 0, meanNorm = 0;
    for (int i = 0; i < n; i++) {
        turnaround[i] = finish[i] - arrival[i];
        normTurn[i] = (service[i] > 0) ? (double)turnaround[i] / service[i] : 0;
        meanTurn += turnaround[i];
        meanNorm += normTurn[i];
    }
    meanTurn /= n;
    meanNorm /= n;

    printf("%s\n", title.c_str());
    printf("Process    |");
    for (int i = 0; i < n; i++) printf("  %c  |", name[i]);
    printf("\n");
    printf("Arrival    |");
    for (int i = 0; i < n; i++) printf("%3d  |", arrival[i]);
    printf("\n");
    printf("Service    |");
    for (int i = 0; i < n; i++) printf("%3d  |", service[i]);
    printf(" Mean|\n");
    printf("Finish     |");
    for (int i = 0; i < n; i++) printf("%3d  |", finish[i]);
    printf("-----|\n");
    printf("Turnaround |");
    for (int i = 0; i < n; i++) printf("%3d  |", turnaround[i]);
    printf("%5.2f|\n", meanTurn);
    printf("NormTurn   |");
    for (int i = 0; i < n; i++) printf("%5.2f|", normTurn[i]);
    printf("%5.2f|\n", meanNorm);
}

// =====================================================================
// main: read the input, run every requested policy, print the result
// =====================================================================
int main() {
    string mode, policyList;
    cin >> mode >> policyList >> lastTime >> n;

    for (int i = 0; i < n; i++) {
        string line;
        cin >> line;                                        // e.g. "A,0,3"
        sscanf(line.c_str(), "%c,%d,%d", &name[i], &arrival[i], &service[i]);
        priority[i] = service[i];       // for policy 8 the 3rd number is the priority
    }

    // Simulate long enough for every process to finish
    int total = 0, lastArrival = 0;
    for (int i = 0; i < n; i++) {
        total += service[i];
        if (arrival[i] > lastArrival) lastArrival = arrival[i];
    }
    horizon = lastArrival + total;
    if (horizon < lastTime) horizon = lastTime;
    if (horizon > MAX_TICKS) horizon = MAX_TICKS;

    // Split "1,2-4,3" into pieces and handle each one
    policyList += ",";                  // so the last piece ends with a comma too
    string piece = "";
    for (int k = 0; k < (int)policyList.size(); k++) {
        if (policyList[k] != ',') { piece += policyList[k]; continue; }

        int policy = atoi(piece.c_str());
        int q = 1;
        size_t dash = piece.find('-');
        if (dash != string::npos) q = atoi(piece.substr(dash + 1).c_str());
        piece = "";

        for (int t = 0; t < MAX_TICKS; t++) run[t] = -1;    // start with idle CPU

        if (policy == 1 || policy == 3 || policy == 5) simulateNonPreemptive(policy);
        else if (policy == 4)                          simulateSRT();
        else if (policy == 2 || policy == 6 || policy == 7) simulateQueues(policy, q);
        else if (policy == 8)                          simulateAging(q);
        else continue;

        if (mode == "trace") printTrace(policyName(policy, q), policy == 8);
        else                 printStats(policyName(policy, q), policy == 8);
        printf("\n");                   // blank line after every policy
    }
    return 0;
}