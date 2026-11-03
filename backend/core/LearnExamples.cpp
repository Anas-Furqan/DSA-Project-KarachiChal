#include "core/LearnExamples.h"

#include "core/BFS.h"
#include "core/Dijkstra.h"
#include "core/HeapPicks.h"
#include "ds/AVLTree.h"
#include "ds/HashTable.h"
#include "ds/LinkedList.h"
#include "ds/LinkedQueue.h"
#include "ds/Stack.h"
#include "ds/Trie.h"

using namespace std;

void buildExampleGraph(Graph& g) {
    string names[6] = {"A", "B", "C", "D", "E", "F"};
    double rows[6] = {1, 0, 2, 0, 2, 1};
    double cols[6] = {0, 1, 1, 2, 2, 3};
    for (int i = 0; i < 6; i++) g.addNode(names[i], rows[i], cols[i]);
    g.addEdge(0, 1, 4);
    g.addEdge(0, 2, 2);
    g.addEdge(1, 2, 1);
    g.addEdge(1, 3, 5);
    g.addEdge(2, 3, 8);
    g.addEdge(2, 4, 10);
    g.addEdge(3, 4, 2);
    g.addEdge(3, 5, 6);
    g.addEdge(4, 5, 3);
}

bool exampleDijkstraCase(int caseNo, Graph& g, int& src, int& dst, string& title) {
    buildExampleGraph(g);
    src = 0;
    if (caseNo == 1) {
        dst = 5;
        title = "Case 1: A to F on the normal graph";
    } else if (caseNo == 2) {
        g.setBlocked(3, 4, true);
        dst = 4;
        title = "Case 2: A to E with road D-E blocked";
    } else if (caseNo == 3) {
        dst = g.addNode("G", 2.6, 0);
        title = "Case 3: A to G, and G has no roads";
    } else if (caseNo == 4) {
        g.setTraffic(1, 2, 3.0);
        dst = 3;
        title = "Case 4: A to D with traffic x3 on B-C";
    } else {
        return false;
    }
    return true;
}

bool exampleHeapCase(int caseNo, StepLog& log, string& title) {
    MinHeap heap;
    heap.setStepLog(&log);
    HeapItem out;
    if (caseNo == 1) {
        title = "Heap case 1: push 5, 3, 8, 1, 9, 2 then pop everything";
        double keys[6] = {5, 3, 8, 1, 9, 2};
        for (int i = 0; i < 6; i++) heap.push(makeHeapItem(keys[i], i, i));
    } else if (caseNo == 2) {
        title = "Heap case 3: equal and negative keys, ties broken by order";
        double keys[4] = {4, -3, 4, -3};
        long long orders[4] = {2, 0, 1, 1};
        for (int i = 0; i < 4; i++) {
            log.setName(i, "v" + to_string(i));
            heap.push(makeHeapItem(keys[i], orders[i], i));
        }
    } else {
        return false;
    }
    while (heap.popMin(out)) {
    }
    return true;
}

// Bilal, Omar, Sana and Usman answer a request where the rider offers Rs 600.
// Case 2: Bilal lowers his bid (his old heap entry becomes stale) and Omar goes offline.
bool exampleBidCase(int caseNo, StepLog& log, string& title) {
    string names[4] = {"Bilal", "Omar", "Sana", "Usman"};
    int prices1[4] = {650, 600, 600, 700};
    int prices2[3] = {650, 620, 640};
    double etas[4] = {4, 6, 3, 2};
    for (int i = 0; i < 4; i++) log.setName(i + 1, names[i]);
    log.keyPrefix = "Rs ";
    Bid bids[4];
    bool valid[4];
    MinHeap heap;
    heap.setStepLog(&log);
    int count = caseNo == 1 ? 4 : 3;
    if (caseNo == 1) {
        title = "Bid case 1: four offers, two at the same price (ETA breaks the tie)";
    } else if (caseNo == 2) {
        title = "Bid case 2: Bilal updates his offer and Omar goes offline (lazy deletion)";
    } else {
        return false;
    }
    for (int i = 0; i < count; i++) {
        bids[i].driverId = i + 1;
        bids[i].price = caseNo == 1 ? prices1[i] : prices2[i];
        bids[i].pickupKm = etas[i] / 2;
        bids[i].etaMinutes = etas[i];
        bids[i].expiresAt = 30;
        bids[i].version = 1;
        bids[i].active = true;
        valid[i] = true;
        HeapItem item = makeHeapItem(bids[i].price, (long long)(etas[i] * 100), i + 1);
        item.version = 1;
        heap.push(item);
    }
    if (caseNo == 2) {
        bids[0].price = 610;
        bids[0].version = 2;
        HeapItem item = makeHeapItem(610, (long long)(etas[0] * 100), 1);
        item.version = 2;
        heap.push(item);
        valid[1] = false;
        heap.record(HEAP_LINE_SKIP, "Omar goes offline. The heap is not searched (that would be O(n)); his entry stays and is skipped when popped.", -1, -1);
    }
    Bid out[4];
    popValidBids(heap, bids, valid, count, out, 4, &log);
    return true;
}

bool exampleAvlCase(int caseNo, StepLog& log, string& title) {
    AVLTree tree;
    if (caseNo >= 1 && caseNo <= 4) {
        int orders[4][3] = {{300, 200, 100}, {100, 200, 300}, {100, 300, 200}, {300, 100, 200}};
        string names[4] = {"RR, insert 3.00, 2.00, 1.00", "LL, insert 1.00, 2.00, 3.00", "LR, insert 1.00, 3.00, 2.00",
                           "RL, insert 3.00, 1.00, 2.00"};
        title = "AVL case " + to_string(caseNo) + ": " + names[caseNo - 1];
        tree.setStepLog(&log);
        for (int i = 0; i < 3; i++) tree.insert(orders[caseNo - 1][i], i + 1);
        return true;
    }
    if (caseNo != 5) return false;
    title = "AVL range query: drivers rated 4.00 to 4.50";
    int values[8] = {350, 480, 410, 500, 420, 390, 450, 420};
    for (int i = 0; i < 8; i++) tree.insert(values[i], i + 1);
    tree.setStepLog(&log);
    int ratings[8];
    int ids[8];
    tree.rangeQuery(400, 450, ratings, ids, 8);
    return true;
}

bool exampleBfsCase(int caseNo, StepLog& log, string& title) {
    if (caseNo != 1 && caseNo != 2) return false;
    Graph g;
    buildExampleGraph(g);
    int hops[MAX_NODES];
    if (caseNo == 1) {
        title = "BFS case 1: from A, at most 2 hops (what surge uses)";
        BFS::hopsFrom(g, 0, 2, hops, NULL, &log);
    } else {
        title = "BFS case 2: from A, no hop limit";
        BFS::hopsFrom(g, 0, -1, hops, NULL, &log);
    }
    return true;
}

bool exampleTrieCase(int caseNo, StepLog& log, string& title) {
    string prefixes[3] = {"gul", "CLIF", "gux"};
    if (caseNo < 1 || caseNo > 3) return false;
    Trie trie;
    trie.insert("gulshan-e-iqbal", 0, "Gulshan-e-Iqbal");
    trie.insert("gulistan-e-johar", 1, "Gulistan-e-Johar");
    trie.insert("gulberg", 2, "Gulberg");
    trie.insert("clifton", 3, "Clifton");
    title = "Trie case " + to_string(caseNo) + ": prefix \"" + prefixes[caseNo - 1] + "\" in Gulshan-e-Iqbal, Gulistan-e-Johar, Gulberg, Clifton";
    TrieMatch results[5];
    trie.startsWith(prefixes[caseNo - 1], results, 5, &log);
    return true;
}

void exampleHashCase(StepLog& log, string& title) {
    title = "Hash case 1: phones into 4 buckets, a collision, a rehash, an update and two finds";
    HashTable table(4);
    table.setStepLog(&log);
    table.insert("03001111111", 1);
    table.insert("03005555555", 2);
    table.insert("03002222222", 3);
    table.insert("03003333333", 4);
    table.insert("03001111111", 5);
    int value = 0;
    table.find("03005555555", value);
    table.find("03009999999", value);
}

bool exampleQueueCase(int caseNo, StepLog& log, string& title) {
    LinkedQueue q;
    q.setStepLog(&log);
    int out = 0;
    if (caseNo == 1) {
        title = "Queue case 1: plain FIFO";
        q.enqueue(10);
        q.enqueue(20);
        q.enqueue(30);
        q.dequeue(out);
        q.dequeue(out);
        q.enqueue(40);
        q.dequeue(out);
        q.dequeue(out);
    } else if (caseNo == 2) {
        title = "Queue case 2: cancellation with removeById";
        for (int id = 101; id <= 104; id++) q.enqueue(id);
        q.removeById(102);
        q.removeById(102);
        q.removeById(104);
        q.enqueue(105);
    } else if (caseNo == 3) {
        title = "Queue case 3: empty and single element";
        q.dequeue(out);
        q.removeById(5);
        q.enqueue(5);
        q.removeById(5);
        q.enqueue(6);
        q.dequeue(out);
    } else if (caseNo == 4) {
        title = "Approval queue: Bilal, Omar and Usman register; approve Omar, reject Bilal";
        string names[3] = {"Bilal", "Omar", "Usman"};
        for (int i = 0; i < 3; i++) log.setName(i + 1, names[i]);
        for (int i = 1; i <= 3; i++) q.enqueue(i);
        q.removeById(2);
        q.removeById(1);
        q.removeById(2);
    } else {
        return false;
    }
    return true;
}

// the graph and the undo stack change together, like RideSystem::changeRoad and undoRoad
void exampleStackCase(StepLog& log, string& title) {
    title = "Stack case 1: block D-E and B-D, then undo three times";
    Graph g;
    buildExampleGraph(g);
    for (int i = 0; i < g.roadCount(); i++) {
        const Road& r = g.getRoad(i);
        log.setName(r.id, g.getNode(r.from).name + "-" + g.getNode(r.to).name);
    }
    Stack undo;
    undo.setStepLog(&log);
    int blocks[2][2] = {{3, 4}, {1, 3}};
    for (int i = 0; i < 2; i++) {
        int roadId = g.findRoad(blocks[i][0], blocks[i][1]);
        RoadChange c;
        c.roadId = roadId;
        c.oldTraffic = 1;
        c.oldBlocked = false;
        c.newTraffic = 1;
        c.newBlocked = true;
        undo.push(c);
        g.setBlocked(blocks[i][0], blocks[i][1], true);
    }
    PathResult p = Dijkstra::shortestPath(g, 0, 5);
    undo.record(STACK_LINE_RESTORE, "With both roads blocked, A to F is now " + stepNum(p.distance) + " km (A C E F).", -1);
    RoadChange c;
    for (int i = 0; i < 3; i++) {
        if (!undo.pop(c)) continue;
        const Road& r = g.getRoad(c.roadId);
        g.setBlocked(r.from, r.to, c.oldBlocked);
        p = Dijkstra::shortestPath(g, 0, 5);
        undo.record(STACK_LINE_RESTORE, "Put " + log.nameOf(c.roadId) + " back to open. A to F is now " + stepNum(p.distance) + " km.", -1);
    }
}

void exampleListCase(StepLog& log, string& title) {
    title = "List case 1: Ali's ride history, three rides, read newest first";
    string rides[3] = {"#1001 Saddar to Clifton", "#1002 Clifton to Gulberg", "#1003 Gulberg to Saddar"};
    for (int i = 0; i < 3; i++) log.setName(1001 + i, rides[i]);
    LinkedList history;
    history.setStepLog(&log);
    for (int i = 0; i < 3; i++) history.pushFront(1001 + i);
    int out[3];
    history.traverse(out, 3);
}

void exampleNearbyCase(StepLog& log, string& title) {
    title = "Nearby case 1: MINI request at A, radius 9 km, nearest 2 drivers";
    Graph g;
    buildExampleGraph(g);
    double dist[MAX_NODES];
    Dijkstra::allDistances(g, 0, dist);
    string names[6] = {"Bilal", "Omar", "Sana", "Usman", "Ali", "Zara"};
    int areas[6] = {3, 2, 1, 0, 4, 1};
    bool free[6] = {true, true, false, true, true, true};
    bool mini[6] = {true, true, true, false, true, true};
    NearbyCandidate cands[6];
    for (int i = 0; i < 6; i++) {
        log.setName(i + 1, names[i]);
        cands[i].driverId = i + 1;
        cands[i].areaId = areas[i];
        cands[i].free = free[i];
        cands[i].rightType = mini[i];
    }
    log.keySuffix = " km";
    int ids[2];
    double kms[2];
    int inRadius = 0;
    pickNearest(dist, cands, 6, 9, ids, kms, 2, inRadius, &log);
}
