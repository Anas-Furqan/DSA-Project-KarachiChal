#include "core/BFS.h"
#include "ds/LinkedQueue.h"

using namespace std;

int BFS::hopsFrom(const Graph& g, int src, int maxHops, int hops[], DSTrace* trace, StepLog* log) {
    for (int i = 0; i < g.nodeCount(); i++) hops[i] = -1;
    if (!g.isValidNode(src)) return 0;

    LinkedQueue frontier;
    int state[MAX_NODES];
    int order[MAX_NODES];
    for (int i = 0; i < g.nodeCount(); i++) {
        state[i] = 0;
        order[i] = -1;
    }
    hops[src] = 0;
    frontier.enqueue(src);
    state[src] = 1;
    order[src] = 0;
    int visited = 1;
    string srcName = g.getNode(src).name;
    if (log) record(log, g, hops, state, order, BFS_LINE_START, "hops[" + srcName + "] = 0, enqueue " + srcName + ".", src, -1);

    int u = 0;
    while (frontier.dequeue(u)) {
        state[u] = 2;
        string uName = g.getNode(u).name;
        if (log) record(log, g, hops, state, order, BFS_LINE_DEQUEUE, "Dequeue " + uName + " (" + to_string(hops[u]) + (hops[u] == 1 ? " hop)." : " hops)."), u, -1);
        if (maxHops >= 0 && hops[u] >= maxHops) {
            if (log) record(log, g, hops, state, order, BFS_LINE_LIMIT, uName + " is already " + to_string(maxHops) + " hops away, so its roads are not followed.", u, -1);
            continue;
        }
        int found = 0;
        for (EdgeNode* e = g.neighbors(u); e != NULL; e = e->next) {
            if (!g.isUsable(e->roadId) || hops[e->to] != -1) continue;
            hops[e->to] = hops[u] + 1;
            frontier.enqueue(e->to);
            state[e->to] = 1;
            order[e->to] = visited;
            visited++;
            found++;
            if (log) {
                record(log, g, hops, state, order, BFS_LINE_FOUND, g.getNode(e->to).name + " is new: hops = " + to_string(hops[e->to]) +
                       ", enqueue it.", u, e->to);
            }
        }
        if (log && found == 0) record(log, g, hops, state, order, BFS_LINE_NOTHING, "Every open road from " + uName + " leads to an area already seen.", u, -1);
    }
    if (log) record(log, g, hops, state, order, BFS_LINE_DONE, "The queue is empty: " + to_string(visited) + " areas reached.", -1, -1);
    if (trace) {
        string limit = maxHops >= 0 ? " within " + to_string(maxHops) + " hops" : "";
        trace->add("BFS", "traverse", "O(V+E)", "From " + g.getNode(src).name + ": reached " + to_string(visited) + " areas" + limit);
    }
    return visited;
}

bool BFS::isReachable(const Graph& g, int src, int dst, DSTrace* trace) {
    if (!g.isValidNode(src) || !g.isValidNode(dst)) return false;
    int hops[MAX_NODES];
    hopsFrom(g, src, -1, hops, trace);
    return hops[dst] != -1;
}

int BFS::sumWithinHops(const Graph& g, int src, int maxHops, const int countAt[]) {
    int hops[MAX_NODES];
    hopsFrom(g, src, maxHops, hops, NULL);
    int total = 0;
    for (int u = 0; u < g.nodeCount(); u++) {
        if (hops[u] != -1) total += countAt[u];
    }
    return total;
}

void BFS::record(StepLog* log, const Graph& g, const int hops[], const int state[], const int order[], int line, string text,
                 int mark1, int mark2) {
    log->begin(line, text, mark1, mark2, g.nodeCount());
    for (int i = 0; i < g.nodeCount(); i++) log->cell(g.getNode(i).name, "", hops[i], state[i], order[i]);
}
