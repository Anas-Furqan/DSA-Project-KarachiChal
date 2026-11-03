#pragma once

#include "core/DSTrace.h"
#include "ds/Graph.h"
#include "ds/StepLog.h"

using namespace std;

// pseudo-code lines of the BFS entry in frontend/js/learn/catalog.js
const int BFS_LINE_START = 1;
const int BFS_LINE_DONE = 2;
const int BFS_LINE_DEQUEUE = 3;
const int BFS_LINE_LIMIT = 4;
const int BFS_LINE_NOTHING = 6;
const int BFS_LINE_FOUND = 7;

class BFS {
public:
    // hops[u] = roads from src to u, -1 if not reached. maxHops < 0 means no limit.
    static int hopsFrom(const Graph& g, int src, int maxHops, int hops[], DSTrace* trace = NULL, StepLog* log = NULL);
    static bool isReachable(const Graph& g, int src, int dst, DSTrace* trace = NULL);
    static int sumWithinHops(const Graph& g, int src, int maxHops, const int countAt[]);

private:
    // one cell per area: label = name, a = hops, b = 0 unseen / 1 in queue / 2 done, c = enqueue order
    static void record(StepLog* log, const Graph& g, const int hops[], const int state[], const int order[], int line,
                       string text, int mark1, int mark2);
};
