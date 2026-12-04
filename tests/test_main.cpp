#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

#include "core/Accounts.h"
#include "core/BFS.h"
#include "core/CityMap.h"
#include "core/Dijkstra.h"
#include "core/LearnExamples.h"
#include "core/Models.h"
#include "core/RideSystem.h"
#include "core/Storage.h"
#include "core/SurgeEngine.h"
#include "ds/AVLTree.h"
#include "ds/Graph.h"
#include "ds/HashTable.h"
#include "ds/LinkedList.h"
#include "ds/LinkedQueue.h"
#include "ds/MinHeap.h"
#include "ds/Stack.h"
#include "ds/Trie.h"

using namespace std;

int failedChecks = 0;
int passedTests = 0;
int failedTests = 0;

#define CHECK(cond)                                                                    \
    if (!(cond)) {                                                                     \
        failedChecks++;                                                                \
        cout << "    check failed: " << #cond << " (line " << __LINE__ << ")" << endl; \
    }

void runTest(string name, void (*testFunction)()) {
    int before = failedChecks;
    testFunction();
    if (failedChecks == before) {
        passedTests++;
        cout << "PASS  " << name << endl;
    } else {
        failedTests++;
        cout << "FAIL  " << name << endl;
    }
}

bool nearlyEqual(double a, double b) {
    return fabs(a - b) < 1e-6;
}

// ---------------------------------------------------------------- Graph

void testGraphAddNodesAndEdges() {
    Graph g;
    CHECK(g.nodeCount() == 0);
    int a = g.addNode("A", 1, 2);
    int b = g.addNode("B", 3, 4);
    int c = g.addNode("C", 5, 6);
    CHECK(a == 0 && b == 1 && c == 2);
    int ab = g.addEdge(a, b, 4.5);
    int bc = g.addEdge(b, c, 2.0);
    CHECK(ab == 0 && bc == 1);
    CHECK(g.roadCount() == 2);
    CHECK(g.degree(b) == 2);
    CHECK(g.findRoad(a, b) == ab);
    CHECK(g.findRoad(b, a) == ab);
    CHECK(g.findRoad(a, c) == -1);
    CHECK(g.getNode(c).name == "C");
    CHECK(nearlyEqual(g.effectiveWeight(ab), 4.5));
}

void testGraphRejectsBadEdges() {
    Graph g;
    g.addNode("A", 0, 0);
    g.addNode("B", 0, 0);
    CHECK(g.addEdge(0, 0, 1) == -1);
    CHECK(g.addEdge(0, 5, 1) == -1);
    CHECK(g.addEdge(-1, 1, 1) == -1);
    CHECK(g.addEdge(0, 1, 0) == -1);
    CHECK(g.addEdge(0, 1, -3) == -1);
    CHECK(g.addEdge(0, 1, 2) == 0);
    CHECK(g.addEdge(1, 0, 2) == -1);
    CHECK(g.roadCount() == 1);
}

void testGraphTrafficAndBlocking() {
    Graph g;
    g.addNode("A", 0, 0);
    g.addNode("B", 0, 0);
    int r = g.addEdge(0, 1, 2);
    CHECK(g.setTraffic(0, 1, 3.0));
    CHECK(nearlyEqual(g.effectiveWeight(r), 6.0));
    CHECK(!g.setTraffic(0, 1, 0.5));
    CHECK(!g.setTraffic(0, 1, 3.5));
    CHECK(!g.setTraffic(0, 1, -1));
    CHECK(g.setBlocked(1, 0, true));
    CHECK(!g.isUsable(r));
    CHECK(g.setBlocked(1, 0, true));
    CHECK(g.setBlocked(0, 1, false));
    CHECK(g.isUsable(r));
    CHECK(!g.setBlocked(0, 0, true));
}

void testGraphEmptyAndInvalid() {
    Graph g;
    CHECK(g.neighbors(0) == NULL);
    CHECK(g.degree(3) == 0);
    CHECK(!g.isValidNode(0));
    CHECK(g.findRoad(0, 1) == -1);
    CHECK(g.effectiveWeight(7) == 0);
}

// ------------------------------------------------------------- MinHeap

void testHeapPushPopOrder() {
    MinHeap h;
    double keys[6] = {5, 3, 8, 1, 9, 2};
    for (int i = 0; i < 6; i++) h.push(makeHeapItem(keys[i], i, i));
    CHECK(h.size() == 6);
    CHECK(h.isValidHeap());
    HeapItem top;
    CHECK(h.peek(top) && top.key == 1);
    double expected[6] = {1, 2, 3, 5, 8, 9};
    for (int i = 0; i < 6; i++) {
        HeapItem out;
        CHECK(h.popMin(out));
        CHECK(out.key == expected[i]);
        CHECK(h.isValidHeap());
    }
    CHECK(h.isEmpty());
}

void testHeapEmptyAndSingle() {
    MinHeap h;
    HeapItem out = makeHeapItem(-1, 0, 0);
    CHECK(!h.popMin(out));
    CHECK(!h.peek(out));
    CHECK(out.key == -1);
    h.push(makeHeapItem(7, 0, 42));
    CHECK(h.popMin(out) && out.value == 42);
    CHECK(!h.popMin(out));
}

void testHeapDuplicatesAndNegatives() {
    MinHeap h;
    h.push(makeHeapItem(4, 2, 0));
    h.push(makeHeapItem(-3, 0, 1));
    h.push(makeHeapItem(4, 1, 2));
    h.push(makeHeapItem(-3, 1, 3));
    HeapItem out;
    h.popMin(out);
    CHECK(out.value == 1);
    h.popMin(out);
    CHECK(out.value == 3);
    h.popMin(out);
    CHECK(out.value == 2);
    h.popMin(out);
    CHECK(out.value == 0);
}

void testHeapLarge10k() {
    MinHeap h;
    unsigned int seed = 7;
    for (int i = 0; i < 10000; i++) {
        seed = seed * 1103515245u + 12345u;
        h.push(makeHeapItem((int)(seed % 100000) - 50000, i, i));
    }
    CHECK(h.size() == 10000);
    CHECK(h.isValidHeap());
    double last = -1e9;
    bool sorted = true;
    int count = 0;
    HeapItem out;
    while (h.popMin(out)) {
        if (out.key < last) sorted = false;
        last = out.key;
        count++;
    }
    CHECK(sorted);
    CHECK(count == 10000);
}

// ------------------------------------------------------------ Dijkstra

// Graph used by every Dijkstra dry run in docs/DRY_RUNS.md:
// A-B 4, A-C 2, B-C 1, B-D 5, C-D 8, C-E 10, D-E 2, D-F 6, E-F 3
// the same function builds the Learning Mode "small example"
void buildDryRunGraph(Graph& g) {
    buildExampleGraph(g);
}

bool pathIs(const PathResult& p, int expected[], int n) {
    if (p.nodeCount != n) return false;
    for (int i = 0; i < n; i++) {
        if (p.nodes[i] != expected[i]) return false;
    }
    return true;
}

// Dry run 1: A -> F = A C B D E F, 13 km
void testDijkstraCase1Basic() {
    Graph g;
    buildDryRunGraph(g);
    PathResult p = Dijkstra::shortestPath(g, 0, 5);
    int expected[6] = {0, 2, 1, 3, 4, 5};
    CHECK(p.found);
    CHECK(nearlyEqual(p.distance, 13.0));
    CHECK(pathIs(p, expected, 6));
    CHECK(p.roads[0] == g.findRoad(0, 2));
}

// Dry run 2: block D-E, A -> E = A C E, 12 km
void testDijkstraCase2BlockedEdge() {
    Graph g;
    buildDryRunGraph(g);
    CHECK(g.setBlocked(3, 4, true));
    PathResult p = Dijkstra::shortestPath(g, 0, 4);
    int expected[3] = {0, 2, 4};
    CHECK(p.found);
    CHECK(nearlyEqual(p.distance, 12.0));
    CHECK(pathIs(p, expected, 3));
}

// Dry run 3: isolated node G is unreachable
void testDijkstraCase3Unreachable() {
    Graph g;
    buildDryRunGraph(g);
    int gNode = g.addNode("G", 9, 9);
    PathResult p = Dijkstra::shortestPath(g, 0, gNode);
    CHECK(!p.found);
    CHECK(p.nodeCount == 0);
}

// Dry run 4: traffic x3 on B-C, A -> D = A B D, 9 km
void testDijkstraCase4Traffic() {
    Graph g;
    buildDryRunGraph(g);
    CHECK(g.setTraffic(1, 2, 3.0));
    PathResult p = Dijkstra::shortestPath(g, 0, 3);
    int expected[3] = {0, 1, 3};
    CHECK(p.found);
    CHECK(nearlyEqual(p.distance, 9.0));
    CHECK(pathIs(p, expected, 3));
}

void testDijkstraSameNodeAndInvalid() {
    Graph g;
    buildDryRunGraph(g);
    PathResult same = Dijkstra::shortestPath(g, 2, 2);
    CHECK(same.found && nearlyEqual(same.distance, 0) && same.nodeCount == 1);
    CHECK(!Dijkstra::shortestPath(g, -1, 2).found);
    CHECK(!Dijkstra::shortestPath(g, 0, 99).found);
    Graph empty;
    CHECK(!Dijkstra::shortestPath(empty, 0, 0).found);
}

void testDijkstraAllDistances() {
    Graph g;
    buildDryRunGraph(g);
    int gNode = g.addNode("G", 9, 9);
    double dist[MAX_NODES];
    Dijkstra::allDistances(g, 0, dist);
    double expected[6] = {0, 3, 2, 8, 10, 13};
    bool same = true;
    for (int i = 0; i < 6; i++) {
        if (!nearlyEqual(dist[i], expected[i])) same = false;
    }
    CHECK(same);
    CHECK(dist[gNode] == -1);
    Dijkstra::allDistances(g, 99, dist);
    CHECK(dist[0] == -1);
}

void testDijkstraTraceSteps() {
    Graph g;
    buildDryRunGraph(g);
    DijkstraTrace t;
    Dijkstra::traceSteps(g, 0, 5, t);
    CHECK(t.result.found && nearlyEqual(t.result.distance, 13.0));
    // pops: A0 C2 B3 B4(stale) D8 D10(stale) E10 E12(stale) F13
    CHECK(t.stepCount == 9);
    CHECK(t.steps[0].popped == 0 && t.steps[0].relaxCount == 2);
    CHECK(t.steps[3].stale);
    CHECK(t.steps[t.stepCount - 1].popped == 5);
    DSTrace trace;
    Dijkstra::shortestPath(g, 0, 5, &trace);
    CHECK(trace.size() > 0 && !trace.isTruncated());
}

// Learning Mode example cases: one step per row of the DRY_RUNS.md tables
void testLearnDijkstraExamples() {
    int expectedSteps[4] = {9, 7, 10, 4};
    double expectedKm[4] = {13, 12, 0, 9};
    bool expectedFound[4] = {true, true, false, true};
    for (int c = 1; c <= 4; c++) {
        Graph g;
        int src = 0;
        int dst = 0;
        string title;
        CHECK(exampleDijkstraCase(c, g, src, dst, title));
        DijkstraTrace t;
        Dijkstra::traceSteps(g, src, dst, t);
        CHECK(t.stepCount == expectedSteps[c - 1]);
        CHECK(t.result.found == expectedFound[c - 1]);
        if (expectedFound[c - 1]) CHECK(nearlyEqual(t.result.distance, expectedKm[c - 1]));
    }
    Graph g;
    int src = 0;
    int dst = 0;
    string title;
    CHECK(!exampleDijkstraCase(5, g, src, dst, title));
}

bool lastStepHas(const StepLog& log, string text) {
    LearnStep* last = log.getHead();
    while (last != NULL && last->next != NULL) last = last->next;
    return last != NULL && last->text.find(text) != string::npos;
}

// Learning Mode heap examples: same step counts and results as DRY_RUNS.md sections 2 and 6
void testLearnHeapExamples() {
    string title;
    StepLog heap1;
    CHECK(exampleHeapCase(1, heap1, title) && heap1.size() == 37 && lastStepHas(heap1, "returns 9"));
    StepLog heap3;
    CHECK(exampleHeapCase(2, heap3, title) && heap3.size() == 22 && lastStepHas(heap3, "returns 4 (v0)"));
    StepLog bids1;
    CHECK(exampleBidCase(1, bids1, title) && bids1.size() == 28 && lastStepHas(bids1, "Usman) is valid: offer #4"));
    StepLog bids2;
    CHECK(exampleBidCase(2, bids2, title) && bids2.size() == 29 && lastStepHas(bids2, "(stale), skipped"));
    StepLog nearby;
    exampleNearbyCase(nearby, title);
    CHECK(nearby.size() == 17 && lastStepHas(nearby, "nearest 2"));
    StepLog none;
    CHECK(!exampleBidCase(3, none, title) && !exampleHeapCase(3, none, title));
}

// Learning Mode AVL examples: one rotation per case, then the section 5 range query
void testLearnAvlExamples() {
    string kinds[4] = {"RR", "LL", "LR", "RL"};
    for (int c = 1; c <= 4; c++) {
        StepLog log;
        string title;
        CHECK(exampleAvlCase(c, log, title) && log.size() == 13);
        CHECK(lastStepHas(log, "After the " + kinds[c - 1] + " rotation 2.00"));
    }
    StepLog range;
    string title;
    CHECK(exampleAvlCase(5, range, title) && range.size() == 18);
    int results = 0;
    for (LearnStep* st = range.getHead(); st != NULL; st = st->next) {
        if (st->line == AVL_LINE_OUTPUT) results++;
    }
    CHECK(results == 4);
    StepLog none;
    CHECK(!exampleAvlCase(6, none, title));
}

// Learning Mode BFS examples: the hop limit stops at D and E, without it F is 3 hops away
void testLearnBfsExamples() {
    string title;
    StepLog limited;
    CHECK(exampleBfsCase(1, limited, title) && limited.size() == 13 && lastStepHas(limited, "5 areas reached"));
    StepLog full;
    CHECK(exampleBfsCase(2, full, title) && full.size() == 15 && lastStepHas(full, "6 areas reached"));
    StepLog none;
    CHECK(!exampleBfsCase(3, none, title));
}

// Learning Mode trie examples: the walks and results of DRY_RUNS.md section 4
void testLearnTrieExamples() {
    string title;
    StepLog gul;
    CHECK(exampleTrieCase(1, gul, title) && gul.size() == 12 && lastStepHas(gul, "Return 3 names"));
    StepLog clif;
    CHECK(exampleTrieCase(2, clif, title) && clif.size() == 12 && lastStepHas(clif, "Return 1 name"));
    StepLog gux;
    CHECK(exampleTrieCase(3, gux, title) && gux.size() == 7 && lastStepHas(gux, "Matched 2 of 3 letters"));
    StepLog none;
    CHECK(!exampleTrieCase(4, none, title));
}

// Learning Mode hash example: collision in bucket 1, rehash on the 4th insert, update, found and not found
void testLearnHashExample() {
    StepLog log;
    string title;
    exampleHashCase(log, title);
    CHECK(log.size() == 31 && lastStepHas(log, "not here"));
    int rehashSteps = 0;
    for (LearnStep* st = log.getHead(); st != NULL; st = st->next) {
        if (st->line == HASH_LINE_REHASH) rehashSteps++;
    }
    CHECK(rehashSteps == 2);
}

// Learning Mode queue, stack and list examples (DRY_RUNS.md sections 3, 7, 8 and 11)
void testLearnLinearExamples() {
    int sizes[4] = {9, 16, 8, 10};
    string ends[4] = {"rear is set to null", "enqueue 105", "rear is set to null", "not in the queue"};
    string title;
    for (int c = 1; c <= 4; c++) {
        StepLog log;
        CHECK(exampleQueueCase(c, log, title) && log.size() == sizes[c - 1] && lastStepHas(log, ends[c - 1]));
    }
    StepLog none;
    CHECK(!exampleQueueCase(5, none, title));
    StepLog stack;
    exampleStackCase(stack, title);
    CHECK(stack.size() == 8 && lastStepHas(stack, "nothing to undo"));
    StepLog list;
    exampleListCase(list, title);
    CHECK(list.size() == 7 && list.getHead()->next->next->cells[0].label == "#1003 Gulberg to Saddar");
}

// --------------------------------------------------------- LinkedQueue

// Queue dry run 1: FIFO order
void testQueueCase1Fifo() {
    LinkedQueue q;
    q.enqueue(10);
    q.enqueue(20);
    q.enqueue(30);
    CHECK(q.size() == 3);
    int out = 0;
    CHECK(q.peekFront(out) && out == 10);
    CHECK(q.dequeue(out) && out == 10);
    CHECK(q.dequeue(out) && out == 20);
    q.enqueue(40);
    CHECK(q.dequeue(out) && out == 30);
    CHECK(q.dequeue(out) && out == 40);
    CHECK(q.isEmpty());
}

// Queue dry run 2: cancel 102 from the middle, then the rear
void testQueueCase2CancelById() {
    LinkedQueue q;
    q.enqueue(101);
    q.enqueue(102);
    q.enqueue(103);
    q.enqueue(104);
    CHECK(q.removeById(102));
    CHECK(q.size() == 3);
    CHECK(!q.removeById(102));
    CHECK(q.removeById(104));
    q.enqueue(105);
    int expected[3] = {101, 103, 105};
    int i = 0;
    for (QueueNode* n = q.getFront(); n != NULL; n = n->next) {
        CHECK(i < 3 && n->value == expected[i]);
        i++;
    }
    CHECK(i == 3);
}

// Queue dry run 3: empty and single element
void testQueueCase3EmptyAndSingle() {
    LinkedQueue q;
    int out = -1;
    CHECK(!q.dequeue(out));
    CHECK(!q.peekFront(out));
    CHECK(out == -1);
    CHECK(!q.removeById(5));
    q.enqueue(5);
    CHECK(q.removeById(5));
    CHECK(q.isEmpty());
    q.enqueue(6);
    CHECK(q.dequeue(out) && out == 6);
    CHECK(q.getFront() == NULL);
}

void testQueueLarge10k() {
    LinkedQueue q;
    for (int i = 0; i < 10000; i++) q.enqueue(i);
    CHECK(q.size() == 10000);
    CHECK(q.removeById(5000));
    bool inOrder = true;
    int out = 0;
    int last = -1;
    while (q.dequeue(out)) {
        if (out <= last || out == 5000) inOrder = false;
        last = out;
    }
    CHECK(inOrder);
}

// ----------------------------------------------------------------- BFS

void testBfsHopsAndReachability() {
    Graph g;
    buildDryRunGraph(g);
    int hops[MAX_NODES];
    int reached = BFS::hopsFrom(g, 0, -1, hops);
    CHECK(reached == 6);
    CHECK(hops[0] == 0 && hops[1] == 1 && hops[2] == 1);
    CHECK(hops[3] == 2 && hops[4] == 2 && hops[5] == 3);
    BFS::hopsFrom(g, 0, 2, hops);
    CHECK(hops[5] == -1);
    CHECK(BFS::isReachable(g, 0, 5));
}

void testBfsBlockedRoadsDisconnect() {
    Graph g;
    buildDryRunGraph(g);
    g.setBlocked(3, 5, true);
    g.setBlocked(4, 5, true);
    CHECK(!BFS::isReachable(g, 0, 5));
    CHECK(BFS::isReachable(g, 0, 4));
    CHECK(!BFS::isReachable(g, 0, 77));
    int counts[6] = {1, 1, 1, 1, 1, 1};
    CHECK(BFS::sumWithinHops(g, 5, 2, counts) == 1);
}

// ----------------------------------------------------------- HashTable

void testHashInsertFindErase() {
    HashTable t;
    CHECK(t.insert(7, 70));
    CHECK(t.insert("seven", 7));
    CHECK(!t.insert(7, 71));
    int v = 0;
    CHECK(t.find(7, v) && v == 71);
    CHECK(t.find("seven", v) && v == 7);
    CHECK(!t.find(8, v));
    CHECK(t.size() == 2);
    CHECK(t.erase(7));
    CHECK(!t.erase(7));
    CHECK(!t.contains(7));
    CHECK(t.size() == 1);
}

void testHashNegativesAndCounters() {
    HashTable t;
    t.insert(-5, 1);
    t.insert("", 2);
    CHECK(t.get(-5) == 1);
    CHECK(t.get("") == 2);
    CHECK(t.get("missing") == 0);
    t.addTo("count", 1);
    t.addTo("count", 1);
    t.addTo("count", -1);
    CHECK(t.get("count") == 1);
}

void testHashRehash10k() {
    HashTable t;
    CHECK(t.bucketCount() == 8);
    for (int i = 0; i < 10000; i++) t.insert(i, i * 2);
    CHECK(t.size() == 10000);
    CHECK(t.rehashCount() > 0);
    CHECK(t.loadFactor() <= 0.75);
    bool allFound = true;
    for (int i = 0; i < 10000; i++) {
        int v = 0;
        if (!t.find(i, v) || v != i * 2) allFound = false;
    }
    CHECK(allFound);
    for (int i = 0; i < 10000; i += 2) t.erase(i);
    CHECK(t.size() == 5000);
    CHECK(!t.contains(4) && t.contains(5));
}

void testHashManyCollisions() {
    HashTable t(1);
    for (int i = 0; i < 50; i++) t.insert("key" + to_string(i), i);
    bool ok = true;
    for (int i = 0; i < 50; i++) {
        if (t.get("key" + to_string(i)) != i) ok = false;
    }
    CHECK(ok);
    CHECK(t.longestChain() >= 1);
    t.clear();
    CHECK(t.isEmpty());
}


// --------------------------------------------------------------- Stack

RoadChange makeChange(int roadId, double oldTraffic, bool oldBlocked, double newTraffic, bool newBlocked) {
    RoadChange c;
    c.roadId = roadId;
    c.oldTraffic = oldTraffic;
    c.oldBlocked = oldBlocked;
    c.newTraffic = newTraffic;
    c.newBlocked = newBlocked;
    return c;
}

void testStackPushPopOrder() {
    Stack s;
    CHECK(s.isEmpty());
    s.push(makeChange(1, 1, false, 2, false));
    s.push(makeChange(2, 1, false, 1, true));
    s.push(makeChange(3, 2, false, 3, false));
    CHECK(s.size() == 3);
    RoadChange out;
    CHECK(s.peek(out) && out.roadId == 3);
    CHECK(s.pop(out) && out.roadId == 3);
    CHECK(s.pop(out) && out.roadId == 2);
    CHECK(s.pop(out) && out.roadId == 1);
    CHECK(s.isEmpty() && s.getTop() == NULL);
}

void testStackEmpty() {
    Stack s;
    RoadChange out = makeChange(-1, 0, false, 0, false);
    CHECK(!s.pop(out));
    CHECK(!s.peek(out));
    CHECK(out.roadId == -1);
    for (int i = 0; i < 10000; i++) s.push(makeChange(i, 1, false, 1, true));
    CHECK(s.size() == 10000);
    s.clear();
    CHECK(s.size() == 0);
}

// Stack dry run: block D-E, block B-D, then undo twice
void testStackUndoTwoBlocks() {
    Graph g;
    buildDryRunGraph(g);
    Stack undo;
    int roads[2] = {g.findRoad(3, 4), g.findRoad(1, 3)};
    for (int i = 0; i < 2; i++) {
        const Road& r = g.getRoad(roads[i]);
        undo.push(makeChange(roads[i], r.trafficFactor, r.blocked, r.trafficFactor, true));
        g.setBlocked(r.from, r.to, true);
    }
    CHECK(!g.isUsable(roads[0]) && !g.isUsable(roads[1]));
    CHECK(nearlyEqual(Dijkstra::shortestPath(g, 0, 5).distance, 15.0));
    RoadChange c;
    CHECK(undo.pop(c) && c.roadId == roads[1]);
    g.setBlocked(g.getRoad(c.roadId).from, g.getRoad(c.roadId).to, c.oldBlocked);
    CHECK(g.isUsable(roads[1]) && !g.isUsable(roads[0]));
    CHECK(undo.pop(c) && c.roadId == roads[0]);
    g.setBlocked(g.getRoad(c.roadId).from, g.getRoad(c.roadId).to, c.oldBlocked);
    CHECK(g.isUsable(roads[0]));
    CHECK(!undo.pop(c));
}

// ---------------------------------------------------------------- Trie

void addNames(Trie& t) {
    t.insert("gulshan-e-iqbal", 0, "Gulshan-e-Iqbal");
    t.insert("gulistan-e-johar", 1, "Gulistan-e-Johar");
    t.insert("gulberg", 2, "Gulberg");
    t.insert("clifton", 3, "Clifton");
}

// Trie dry run 1: "gul" has three completions in alphabet order
void testTrieCase1SharedPrefix() {
    Trie t;
    addNames(t);
    TrieMatch results[5];
    int found = t.startsWith("gul", results, 5);
    CHECK(found == 3);
    CHECK(results[0].word == "Gulberg");
    CHECK(results[1].word == "Gulistan-e-Johar");
    CHECK(results[2].word == "Gulshan-e-Iqbal");
    CHECK(t.wordCount() == 4);
}

// Trie dry run 2: case-insensitive
void testTrieCase2CaseInsensitive() {
    Trie t;
    addNames(t);
    TrieMatch results[5];
    int found = t.startsWith("CLIF", results, 5);
    CHECK(found == 1 && results[0].value == 3);
    CHECK(t.contains("Clifton"));
    CHECK(!t.contains("Clif"));
}

// Trie dry run 3: no match
void testTrieCase3NoMatch() {
    Trie t;
    addNames(t);
    TrieMatch results[5];
    CHECK(t.startsWith("gux", results, 5) == 0);
    CHECK(t.matchedLength("gux") == 2);
    CHECK(t.startsWith("z", results, 5) == 0);
}

void testTrieEdgeInputs() {
    Trie t;
    addNames(t);
    TrieMatch results[5];
    CHECK(t.startsWith("", results, 5) == 0);
    CHECK(t.startsWith("gul", results, 0) == 0);
    CHECK(t.startsWith("g@l", results, 5) == 0);
    CHECK(!t.insert("", 9, ""));
    CHECK(!t.insert("bad#name", 9, ""));
    CHECK(t.wordCount() == 4);
    string longText(300, 'a');
    CHECK(t.startsWith(longText, results, 5) == 0);
}

void testTrieLimitAndDedupe() {
    Trie t;
    for (int i = 0; i < 10; i++) t.insert("area " + to_string(i), i, "");
    t.insert("area alias", 0, "Area 0");
    TrieMatch results[5];
    CHECK(t.startsWith("area", results, 5) == 5);
    TrieMatch all[20];
    CHECK(t.startsWith("area", all, 20) == 10);
}

void testTrieBranchView() {
    Trie t;
    addNames(t);
    TrieViewNode view[60];
    int count = t.branchView("gul", view, 60);
    CHECK(count > 4);
    CHECK(view[0].parent == -1);
    int onPath = 0;
    for (int i = 0; i < count; i++) {
        if (view[i].onPath) onPath++;
    }
    CHECK(onPath == 4);
}

// ----------------------------------------------------------------- AVL
// Higher rating comes first, so inserting 300, 200, 100 is like 1, 2, 3 in a normal BST.

// AVL dry run 1 (RR)
void testAvlCase1RR() {
    AVLTree t;
    t.insert(300, 1);
    t.insert(200, 2);
    CHECK(t.lastRotationCount() == 0);
    t.insert(100, 3);
    CHECK(t.rotationCount("RR") == 1);
    CHECK(t.lastRotationCount() == 1);
    CHECK(t.height() == 2 && t.isValidAVL());
    AVLViewNode v[10];
    t.view(v, 10);
    CHECK(v[0].driverId == 2);
}

// AVL dry run 2 (LL)
void testAvlCase2LL() {
    AVLTree t;
    t.insert(100, 1);
    t.insert(200, 2);
    t.insert(300, 3);
    CHECK(t.rotationCount("LL") == 1);
    AVLViewNode v[10];
    t.view(v, 10);
    CHECK(v[0].driverId == 2 && t.isValidAVL());
}

// AVL dry run 3 (LR)
void testAvlCase3LR() {
    AVLTree t;
    t.insert(100, 1);
    t.insert(300, 3);
    t.insert(200, 2);
    CHECK(t.rotationCount("LR") == 1);
    AVLViewNode v[10];
    t.view(v, 10);
    CHECK(v[0].driverId == 2 && t.isValidAVL());
}

// AVL dry run 4 (RL)
void testAvlCase4RL() {
    AVLTree t;
    t.insert(300, 3);
    t.insert(100, 1);
    t.insert(200, 2);
    CHECK(t.rotationCount("RL") == 1);
    AVLViewNode v[10];
    t.view(v, 10);
    CHECK(v[0].driverId == 2 && t.isValidAVL());
}

void testAvlDuplicateRatings() {
    AVLTree t;
    t.insert(450, 7);
    t.insert(450, 3);
    t.insert(450, 5);
    t.insert(490, 9);
    CHECK(!t.insert(450, 3));
    CHECK(t.size() == 4);
    int ratings[10];
    int ids[10];
    int n = t.topN(ratings, ids, 10);
    CHECK(n == 4);
    CHECK(ids[0] == 9 && ids[1] == 3 && ids[2] == 5 && ids[3] == 7);
}

void testAvlDeleteAndUpdate() {
    AVLTree t;
    for (int i = 1; i <= 7; i++) t.insert(400 + i * 10, i);
    CHECK(!t.remove(999, 1));
    CHECK(t.remove(440, 4));
    CHECK(!t.contains(440, 4));
    CHECK(t.size() == 6 && t.isValidAVL());
    t.remove(420, 2);
    t.insert(500, 2);
    int ratings[3];
    int ids[3];
    CHECK(t.topN(ratings, ids, 3) == 3);
    CHECK(ids[0] == 2 && ratings[0] == 500);
    AVLTree empty;
    CHECK(!empty.remove(1, 1));
    CHECK(empty.topN(ratings, ids, 3) == 0);
}

void testAvlLargeStaysBalanced() {
    AVLTree t;
    for (int i = 0; i < 1000; i++) t.insert(100 + (i % 400), i);
    CHECK(t.size() == 1000);
    CHECK(t.isValidAVL());
    CHECK(t.height() <= 15);
    for (int i = 0; i < 1000; i += 3) t.remove(100 + (i % 400), i);
    CHECK(t.isValidAVL());
}

void testAvlRangeQuery() {
    AVLTree t;
    int values[8] = {350, 480, 410, 500, 420, 390, 450, 420};
    for (int i = 0; i < 8; i++) t.insert(values[i], i + 1);
    int ratings[10];
    int ids[10];
    int n = t.rangeQuery(400, 450, ratings, ids, 10);
    CHECK(n == 4);
    CHECK(ratings[0] == 450 && ratings[1] == 420 && ratings[2] == 420 && ratings[3] == 410);
    CHECK(ids[1] == 5 && ids[2] == 8);
    CHECK(t.rangeQuery(100, 500, ratings, ids, 10) == 8);
    CHECK(t.rangeQuery(100, 500, ratings, ids, 3) == 3 && ratings[0] == 500);
    CHECK(t.rangeQuery(460, 470, ratings, ids, 10) == 0);
    CHECK(t.rangeQuery(450, 400, ratings, ids, 10) == 0);
    AVLTree empty;
    CHECK(empty.rangeQuery(0, 500, ratings, ids, 10) == 0);
}

// ---------------------------------------------------------- LinkedList

void testListPushFrontNewestFirst() {
    LinkedList list;
    list.pushFront(1001);
    list.pushFront(1002);
    list.pushFront(1003);
    CHECK(list.size() == 3);
    CHECK(list.getHead()->value == 1003);
    CHECK(list.getHead()->next->next->value == 1001);
}

void testListRemoveAndEmpty() {
    LinkedList list;
    int out = 0;
    CHECK(!list.popFront(out));
    CHECK(!list.remove(4));
    list.pushFront(1);
    list.pushFront(2);
    list.pushFront(3);
    CHECK(list.remove(2));
    CHECK(list.contains(1) && !list.contains(2));
    CHECK(list.remove(3));
    CHECK(list.remove(1));
    CHECK(list.isEmpty() && list.getHead() == NULL);
}

void testListLarge() {
    LinkedList list;
    for (int i = 0; i < 10000; i++) list.pushFront(i);
    CHECK(list.size() == 10000);
    CHECK(list.getHead()->value == 9999);
    list.clear();
    CHECK(list.size() == 0);
}

// ------------------------------------------------------------- CityMap

string dryRunMapJson() {
    return "{\"areas\":["
           "{\"id\":0,\"name\":\"A\",\"lat\":24.80,\"lng\":67.00},{\"id\":1,\"name\":\"B\",\"lat\":24.82,\"lng\":67.02},"
           "{\"id\":2,\"name\":\"C\",\"lat\":24.81,\"lng\":67.01},{\"id\":3,\"name\":\"D\",\"lat\":24.84,\"lng\":67.03},"
           "{\"id\":4,\"name\":\"E\",\"lat\":24.85,\"lng\":67.04},{\"id\":5,\"name\":\"F\",\"lat\":24.87,\"lng\":67.05}],"
           "\"roads\":[{\"from\":0,\"to\":1,\"km\":4},{\"from\":0,\"to\":2,\"km\":2},{\"from\":1,\"to\":2,\"km\":1},"
           "{\"from\":1,\"to\":3,\"km\":5},{\"from\":2,\"to\":3,\"km\":8},{\"from\":2,\"to\":4,\"km\":10},"
           "{\"from\":3,\"to\":4,\"km\":2},{\"from\":3,\"to\":5,\"km\":6},{\"from\":4,\"to\":5,\"km\":3}]}";
}

void testCityMapLoadsValidJson() {
    CityMap m;
    string error;
    CHECK(m.loadFromJsonText(dryRunMapJson(), error));
    CHECK(error.empty());
    CHECK(m.areaCount() == 6);
    CHECK(m.graph().roadCount() == 9);
    CHECK(m.findAreaByName("  d ") == 3);
    CHECK(m.findAreaByName("Z") == -1);
    CHECK(m.areaName(99) == "?");
}

void testCityMapRejectsBadFiles() {
    CityMap m;
    string error;
    CHECK(!m.loadFromFile("no/such/file.json", error));
    CHECK(error.find("not found") != string::npos);
    CHECK(!m.loadFromJsonText("{not json", error));
    CHECK(!m.loadFromJsonText("{\"areas\":[]}", error));
    CHECK(!m.loadFromJsonText("{\"areas\":[],\"roads\":[]}", error));
    string dupName = "{\"areas\":[{\"id\":0,\"name\":\"A\",\"lat\":1,\"lng\":1},{\"id\":1,\"name\":\" a \",\"lat\":1,\"lng\":1}],\"roads\":[]}";
    CHECK(!m.loadFromJsonText(dupName, error));
    CHECK(error.find("Duplicate area name") != string::npos);
    string badRoad = "{\"areas\":[{\"id\":0,\"name\":\"A\",\"lat\":1,\"lng\":1}],\"roads\":[{\"from\":0,\"to\":9,\"km\":1}]}";
    CHECK(!m.loadFromJsonText(badRoad, error));
    CHECK(error.find("unknown area") != string::npos);
    string negative = "{\"areas\":[{\"id\":0,\"name\":\"A\",\"lat\":1,\"lng\":1},{\"id\":1,\"name\":\"B\",\"lat\":1,\"lng\":1}],"
                      "\"roads\":[{\"from\":0,\"to\":1,\"km\":-2}]}";
    CHECK(!m.loadFromJsonText(negative, error));
    CHECK(error.find("non-positive") != string::npos);
    CHECK(m.areaCount() == 0);
}

void testCityMapRealKarachiFile() {
    CityMap m;
    string error;
    CHECK(m.loadFromFile("data/karachi_map.json", error));
    CHECK(m.areaCount() >= 70 && m.areaCount() <= 90);
    TrieMatch results[5];
    int found = m.search("gul", results, 5);
    CHECK(found >= 2);
    CHECK(m.search("iqbal", results, 5) >= 1);
    CHECK(m.search("", results, 5) == 0);
    CHECK(m.search("@@@", results, 5) == 0);
    int saddar = m.findAreaByName("saddar");
    CHECK(saddar >= 0);
    bool connected = true;
    for (int i = 0; i < m.areaCount(); i++) {
        if (!BFS::isReachable(m.graph(), saddar, i)) connected = false;
    }
    CHECK(connected);
}

// -------------------------------------------------------- Models/Surge

void testModelsFareAndRideType() {
    Settings s = defaultSettings();
    CHECK(computeFare(s, RideType::BIKE, 10, 1.0) == 310);
    CHECK(computeFare(s, RideType::MINI, 10, 1.0) == 520);
    CHECK(computeFare(s, RideType::AC, 10, 2.0) == 1460);
    CHECK(minimumFare(s, 500) == 400 && minimumFare(s, 501) == 401);
    CHECK(maximumFare(s, 500) == 1000);
    RideType t;
    CHECK(parseRideType("bike", t) && t == RideType::BIKE);
    CHECK(parseRideType("Ac", t) && t == RideType::AC);
    CHECK(!parseRideType("TRUCK", t));
    CHECK(!parseRideType("", t));
}

void testEventOrderTies() {
    MinHeap h;
    HeapItem a = makeHeapItem(5.0, 2, 1002);
    HeapItem b = makeHeapItem(5.0, 1, 1001);
    HeapItem c = makeHeapItem(1.0, 3, 1003);
    h.push(a);
    h.push(b);
    h.push(c);
    HeapItem out;
    h.popMin(out);
    CHECK(out.value == 1003);
    h.popMin(out);
    CHECK(out.value == 1001);
    h.popMin(out);
    CHECK(out.value == 1002);
}

void testSurgeMultiplierSteps() {
    CHECK(SurgeEngine::multiplierFor(0, 0) == 1.0);
    CHECK(SurgeEngine::multiplierFor(1, 2) == 1.0);
    CHECK(SurgeEngine::multiplierFor(1, 1) == 1.25);
    CHECK(SurgeEngine::multiplierFor(2, 1) == 1.5);
    CHECK(SurgeEngine::multiplierFor(3, 1) == 2.0);
    CHECK(SurgeEngine::multiplierFor(5, 0) == 2.0);
    CHECK(SurgeEngine::multiplierFor(-3, 4) == 1.0);
}

void testSurgeBfsTwoHops() {
    Graph g;
    buildDryRunGraph(g);
    SurgeEngine s;
    int demand[6] = {4, 0, 0, 0, 0, 0};
    int freeDrivers[6] = {0, 0, 0, 0, 0, 1};
    s.recompute(g, demand, freeDrivers);
    CHECK(s.multiplierAt(0) == 2.0);
    CHECK(s.infoAt(0).supply == 0);
    freeDrivers[3] = 2;
    s.recompute(g, demand, freeDrivers);
    CHECK(s.infoAt(0).supply == 2);
    CHECK(s.multiplierAt(0) == 1.5);
    CHECK(s.multiplierAt(1) == 1.0);
    CHECK(s.multiplierAt(99) == 1.0);
}

// ------------------------------------------------------------- Storage

void writeRawFile(string path, string text) {
    ofstream out(path.c_str());
    out << text;
}

void removeTestFiles(string path) {
    remove(path.c_str());
    remove((path + ".tmp").c_str());
    remove((path + ".bad").c_str());
}

void testStorageSaveAndReload() {
    string path = "build/test_store.json";
    removeTestFiles(path);
    json data = json::array();
    for (int i = 0; i < 3; i++) {
        json row;
        row["id"] = i + 1;
        row["name"] = "Driver " + to_string(i + 1);
        row["rating"] = 4.5;
        data.push_back(row);
    }
    CHECK(Storage::writeJson(path, data));
    CHECK(!Storage::fileExists(path + ".tmp"));
    string warning;
    json loaded = Storage::readArray(path, warning);
    CHECK(warning.empty());
    CHECK(loaded == data);
    CHECK(Storage::writeJson(path, json::array()));
    CHECK(Storage::readArray(path, warning).size() == 0);
    removeTestFiles(path);
}

void testStorageMissingFile() {
    string path = "build/test_missing.json";
    removeTestFiles(path);
    string warning;
    json loaded = Storage::readArray(path, warning);
    CHECK(loaded.is_array() && loaded.size() == 0);
    CHECK(!warning.empty());
    CHECK(Storage::fileExists(path));
    removeTestFiles(path);
}

void testStorageCorruptedFile() {
    string path = "build/test_bad.json";
    removeTestFiles(path);
    writeRawFile(path, "[{\"id\": 1, \"name\": \"Ali\"},\n{\"id\": 2, broken line here\n");
    string warning;
    json loaded = Storage::readArray(path, warning);
    CHECK(loaded.size() == 0);
    CHECK(warning.find(".bad") != string::npos);
    CHECK(Storage::fileExists(path + ".bad"));
    CHECK(Storage::readArray(path, warning).size() == 0 && warning.empty());
    writeRawFile(path, "{\"not\": \"an array\"}");
    CHECK(Storage::readArray(path, warning).size() == 0 && !warning.empty());
    removeTestFiles(path);
}

void testStorageRecoversTmpFile() {
    string path = "build/test_tmp.json";
    removeTestFiles(path);
    writeRawFile(path + ".tmp", "[{\"id\": 7}]");
    string warning;
    json loaded = Storage::readArray(path, warning);
    CHECK(loaded.size() == 1 && loaded[0]["id"] == 7);
    CHECK(!Storage::fileExists(path + ".tmp"));
    removeTestFiles(path);
}

// ------------------------------------------------------------ Accounts

void resetAccountFiles(string folder) {
    removeTestFiles(folder + "users.json");
    removeTestFiles(folder + "drivers.json");
}

void testAccountsRegisterRider() {
    resetAccountFiles("build/acc_");
    Accounts a;
    a.setDataFolder("build/acc_");
    OpResult r = a.registerRider("Ali Khan", "03001234567", "secret1", false);
    CHECK(r.ok && r.id == 1);
    CHECK(a.registerRider("Sara", "03001234567", "secret2", false).code == "DUPLICATE_PHONE");
    CHECK(a.registerRider("", "03001112222", "secret1", false).code == "MISSING_FIELD");
    CHECK(a.registerRider("   ", "03001112222", "secret1", false).code == "MISSING_FIELD");
    CHECK(a.registerRider("Sara", "", "secret1", false).code == "MISSING_FIELD");
    CHECK(a.registerRider("Sara", "0300-111", "secret1", false).code == "INVALID_PHONE");
    CHECK(a.registerRider("Sara", "03001112222", "", false).code == "MISSING_FIELD");
    CHECK(a.registerRider("Sara", "03001112222", "abc", false).code == "SHORT_PASSWORD");
    CHECK(a.registerRider(string(41, 'x'), "03001112222", "secret1", false).code == "INVALID_NAME");
    CHECK(a.riderCount() == 1);
    CHECK(a.findRider(1)->passwordHash != "secret1");
    CHECK(a.findRider(1)->passwordHash == Accounts::hashPassword("03001234567", "secret1"));
}

void testAccountsRegisterDriver() {
    resetAccountFiles("build/acc_");
    Accounts a;
    a.setDataFolder("build/acc_");
    OpResult d = a.registerDriver("Bilal", "03111111111", "driver1", "mini", "khi 1234", 3, 30, false);
    CHECK(d.ok);
    Driver* bilal = a.findDriver(d.id);
    CHECK(bilal->status == DriverStatus::PENDING && bilal->plate == "KHI1234" && bilal->type == RideType::MINI);
    CHECK(a.registerDriver("Omar", "03122222222", "driver2", "AC", "KHI1234", 3, 30, false).code == "DUPLICATE_PLATE");
    CHECK(a.registerDriver("Omar", "03111111111", "driver2", "AC", "KHI999", 3, 30, false).code == "DUPLICATE_PHONE");
    CHECK(a.registerDriver("Omar", "03122222222", "driver2", "TRUCK", "KHI999", 3, 30, false).code == "INVALID_RIDE_TYPE");
    CHECK(a.registerDriver("Omar", "03122222222", "driver2", "AC", "K#", 3, 30, false).code == "INVALID_PLATE");
    CHECK(a.registerDriver("Omar", "03122222222", "driver2", "AC", "", 3, 30, false).code == "MISSING_FIELD");
    CHECK(a.registerDriver("Omar", "03122222222", "driver2", "AC", "KHI999", 30, 30, false).code == "INVALID_AREA");
    CHECK(a.registerDriver("Omar", "03122222222", "driver2", "AC", "KHI999", -1, 30, false).code == "INVALID_AREA");
    CHECK(a.registerRider("Rider", "03111111111", "secret1", false).code == "DUPLICATE_PHONE");
    CHECK(a.driverCount() == 1 && a.pendingDrivers().size() == 1);
}

void testAccountsLoginAndSessions() {
    resetAccountFiles("build/acc_");
    Accounts a;
    a.setDataFolder("build/acc_");
    a.registerRider("Ali", "03001234567", "secret1", false);
    a.registerDriver("Bilal", "03111111111", "driver1", "BIKE", "KHI1", 0, 30, false);
    string token;
    Role role = Role::NONE;
    int id = 0;
    CHECK(a.login("03001234567", "wrong-pass", token, role, id).code == "INVALID_LOGIN");
    CHECK(a.login("03009999999", "secret1", token, role, id).code == "INVALID_LOGIN");
    CHECK(a.login("", "", token, role, id).code == "MISSING_FIELD");
    CHECK(a.login("03001234567", "secret1", token, role, id).ok);
    CHECK(role == Role::RIDER && id == 1 && token[0] == 'R');
    Role checked = Role::NONE;
    int checkedId = 0;
    CHECK(a.checkSession(token, checked, checkedId) == SessionCheck::OK);
    CHECK(checked == Role::RIDER && checkedId == 1);
    CHECK(a.checkSession("R-not-a-real-token", checked, checkedId) == SessionCheck::MISSING);
    CHECK(a.checkSession("", checked, checkedId) == SessionCheck::MISSING);
    a.logout(token);
    CHECK(a.checkSession(token, checked, checkedId) == SessionCheck::MISSING);
    string driverToken;
    CHECK(a.login("03111111111", "driver1", driverToken, role, id).ok && role == Role::DRIVER);
    CHECK(a.checkSession(driverToken, checked, checkedId) == SessionCheck::OK && checked == Role::DRIVER);
    string adminToken;
    CHECK(!a.login("admin", "nope", adminToken, role, id).ok);
    CHECK(a.login("admin", "admin123", adminToken, role, id).ok && role == Role::ADMIN && id == 0);
    CHECK(driverToken != adminToken && a.sessionTable().size() == 2);
}

// Approval queue dry run: Bilal, Omar, Usman register; approve Omar first, reject Bilal
void testAccountsApprovalQueue() {
    resetAccountFiles("build/acc_");
    Accounts a;
    a.setDataFolder("build/acc_");
    int bilal = a.registerDriver("Bilal", "03111111111", "driver1", "BIKE", "KHI1", 0, 30, false).id;
    int omar = a.registerDriver("Omar", "03122222222", "driver2", "MINI", "KHI2", 1, 30, false).id;
    int usman = a.registerDriver("Usman", "03133333333", "driver3", "AC", "KHI3", 2, 30, false).id;
    int front = 0;
    CHECK(a.pendingDrivers().peekFront(front) && front == bilal);
    DSTrace trace;
    CHECK(a.approveDriver(omar, trace).ok);
    CHECK(a.findDriver(omar)->status == DriverStatus::OFFLINE);
    CHECK(a.findDriver(omar)->notifications.size() == 1);
    CHECK(a.approveDriver(omar, trace).code == "NOT_PENDING");
    CHECK(a.rejectDriver(bilal, " ", trace).code == "MISSING_FIELD");
    CHECK(a.rejectDriver(bilal, "Plate photo unclear", trace).ok && a.findDriver(bilal)->status == DriverStatus::REJECTED);
    CHECK(a.findDriver(bilal)->rejectReason == "Plate photo unclear");
    CHECK(a.approveDriver(bilal, trace).code == "NOT_PENDING");
    CHECK(a.approveDriver(99, trace).httpStatus == 404);
    CHECK(a.pendingDrivers().size() == 1);
    CHECK(a.pendingDrivers().peekFront(front) && front == usman);
}

void testAccountsSaveAndReload() {
    resetAccountFiles("build/acc_");
    int driverId = 0;
    {
        Accounts a;
        a.setDataFolder("build/acc_");
        a.registerRider("Ali", "03001234567", "secret1", false);
        driverId = a.registerDriver("Bilal", "03111111111", "driver1", "MINI", "KHI1", 4, 30, false).id;
        a.registerDriver("Omar", "03122222222", "driver2", "AC", "KHI2", 5, 30, false);
        DSTrace trace;
        a.approveDriver(driverId, trace);
        a.addRating(*a.findDriver(driverId), 4, trace);
        a.addRating(*a.findDriver(driverId), 5, trace);
    }
    Accounts b;
    b.setDataFolder("build/acc_");
    string log;
    b.load(log);
    CHECK(log.empty());
    CHECK(b.riderCount() == 1 && b.driverCount() == 2);
    Driver* d = b.findDriver(driverId);
    CHECK(d != NULL && d->status == DriverStatus::OFFLINE && d->rating == 450 && d->ratingCount == 2);
    CHECK(b.leaderboard().contains(450, driverId));
    CHECK(b.pendingDrivers().size() == 1);
    string token;
    Role role;
    int id = 0;
    CHECK(b.login("03111111111", "driver1", token, role, id).ok && id == driverId);
    CHECK(b.registerRider("New", "03001234567", "secret1", false).code == "DUPLICATE_PHONE");
    CHECK(b.registerRider("New", "03007654321", "secret1", false).id == 2);
}

void testAccountsBadDataFiles() {
    resetAccountFiles("build/acc_");
    writeRawFile("build/acc_users.json", "[{\"id\": 1, \"name\": \"Ali\", \"phone\": \"03001234567\", \"passwordHash\": \"x\"},"
                                         " {\"id\": 1, \"name\": \"Copy\", \"phone\": \"03001234568\", \"passwordHash\": \"x\"},"
                                         " {\"id\": 2, \"name\": \"No phone\"}, 42]");
    writeRawFile("build/acc_drivers.json", "[{\"id\": 1, \"name\": \"Bilal\", broken");
    Accounts a;
    a.setDataFolder("build/acc_");
    string log;
    a.load(log);
    CHECK(a.riderCount() == 1 && a.findRider(1)->name == "Ali");
    CHECK(a.driverCount() == 0);
    CHECK(log.find("duplicate") != string::npos);
    CHECK(log.find("missing fields") != string::npos);
    CHECK(Storage::fileExists("build/acc_drivers.json.bad"));
    resetAccountFiles("build/acc_");
}

// ---------------------------------------------------------- RideSystem

void resetRideFiles(string folder) {
    resetAccountFiles(folder);
    removeTestFiles(folder + "rides.json");
    removeTestFiles(folder + "roads.json");
    removeTestFiles(folder + "settings.json");
}

bool traceHas(const DSTrace& trace, string text) {
    for (TraceNode* t = trace.getHead(); t != NULL; t = t->next) {
        if (t->detail.find(text) != string::npos) return true;
    }
    return false;
}

// RideSystem on the 6-node dry run map (A..F = areas 0..5), data files in build/rs_*
struct Flow {
    RideSystem* sys;
    DSTrace trace;
    int phoneCounter;

    Flow(bool freshFiles) {
        if (freshFiles) resetRideFiles("build/rs_");
        writeRawFile("build/dry_map.json", dryRunMapJson());
        phoneCounter = 0;
        sys = new RideSystem();
        string error;
        string log;
        sys->init("build/dry_map.json", "build/rs_", error, log);
    }

    ~Flow() {
        delete sys;
    }

    string nextPhone() {
        phoneCounter++;
        return "0300000" + to_string(1000 + phoneCounter);
    }

    int addRider(string name) {
        return sys->accounts().registerRider(name, nextPhone(), "secret1", false).id;
    }

    int addDriver(string name, string type, int area) {
        int id = sys->accounts().registerDriver(name, nextPhone(), "secret1", type, "KHI" + to_string(phoneCounter), area, 6,
                                                false).id;
        sys->approveDriver(id, trace);
        sys->goOnline(id, area, trace);
        return id;
    }

    Driver* driver(int id) {
        return sys->accounts().findDriver(id);
    }

    Ride* ride(int id) {
        return sys->findRide(id);
    }

    // the dry runs in docs/DRY_RUNS.md use a 5 km radius
    void setRadius(double km) {
        Settings s = sys->settings();
        s.searchRadiusKm = km;
        sys->setSettings(s);
    }
};

void testRideSystemClock() {
    Flow f(true);
    CHECK(f.sys->now() == 0);
    f.sys->advance(2.5);
    CHECK(nearlyEqual(f.sys->now(), 2.5));
    CHECK(f.sys->getDemoSpeed() == 10);
    CHECK(!f.sys->setDemoSpeed(0) && !f.sys->setDemoSpeed(100));
    CHECK(f.sys->setDemoSpeed(20) && f.sys->getDemoSpeed() == 20);
    RideSystem* broken = new RideSystem();
    string error;
    string log;
    CHECK(!broken->init("missing.json", "build/rs_", error, log));
    delete broken;
}

// requests a ride at the estimated fare (fare 0 when there is no route, so the request fails as UNREACHABLE)
OpResult requestAtEstimate(Flow& f, int rider, int pickup, int drop, RideType type) {
    double km = 0;
    int estimate = f.sys->estimateFare(pickup, drop, type, km, NULL);
    return f.sys->requestRide(rider, pickup, drop, type, estimate > 0 ? estimate : 0, f.trace);
}

// A -> F MINI: 13 km, estimate 640, minimum 512 (80%), maximum 1280 (2x)
void testRequestFareLimits() {
    Flow f(true);
    int rider = f.addRider("Ali");
    double km = 0;
    CHECK(f.sys->estimateFare(0, 5, RideType::MINI, km, NULL) == 640 && nearlyEqual(km, 13));
    OpResult low = f.sys->requestRide(rider, 0, 5, RideType::MINI, 511, f.trace);
    CHECK(low.code == "BELOW_MIN_FARE" && low.message == "Minimum fare is Rs 512");
    CHECK(f.sys->requestRide(rider, 0, 5, RideType::MINI, 1281, f.trace).code == "ABOVE_MAX_FARE");
    OpResult ok = f.sys->requestRide(rider, 0, 5, RideType::MINI, 576, f.trace);
    CHECK(ok.ok);
    Ride* r = f.ride(ok.id);
    CHECK(r->status == RideStatus::SEARCHING && r->offerFare == 576 && r->estimatedFare == 640);
    CHECK(f.sys->requestRide(rider, 1, 2, RideType::MINI, 300, f.trace).code == "ACTIVE_RIDE");
    CHECK(f.sys->requestRide(rider, 2, 2, RideType::MINI, 300, f.trace).code == "SAME_LOCATION");
}

// the request reaches free MINI drivers within 5 km only; a driver who comes online nearby joins later
void testRequestGoesToNearbyDrivers() {
    Flow f(true);
    f.setRadius(5);
    int rider = f.addRider("Ali");
    int atC = f.addDriver("Mini C", "MINI", 2);
    int atB = f.addDriver("Mini B", "MINI", 1);
    int atD = f.addDriver("Mini D", "MINI", 3);
    int acC = f.addDriver("AC C", "AC", 2);
    Ride* r = f.ride(requestAtEstimate(f, rider, 0, 5, RideType::MINI).id);
    CHECK(r->nearbyCount == 2 && r->nearby[0] == atC && r->nearby[1] == atB);
    int ids[10];
    CHECK(f.sys->requestsFor(*f.driver(atC), ids, 10) == 1 && ids[0] == r->id);
    CHECK(f.sys->requestsFor(*f.driver(atD), ids, 10) == 0);
    CHECK(f.sys->requestsFor(*f.driver(acC), ids, 10) == 0);
    CHECK(f.sys->placeBid(atD, r->id, 640, f.trace).code == "NOT_NEARBY");
    int late = f.addDriver("Late A", "MINI", 0);
    CHECK(r->nearbyCount == 3 && r->nearby[2] == late);
    CHECK(f.sys->searchingQueue().size() == 1);
}

// Bid heap dry run 1: rider offers 600. Driver A (0 km) bids 650, C (2 km) and B (3 km)
// accept at 600. Sorted: C 600 (closer), B 600, A 650. A updates to 620 -> his 650 entry is stale.
void testBidsSortedByPrice() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int atA = f.addDriver("Driver A", "MINI", 0);
    int atC = f.addDriver("Driver C", "MINI", 2);
    int atB = f.addDriver("Driver B", "MINI", 1);
    Ride* r = f.ride(f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id);
    CHECK(f.sys->placeBid(atA, r->id, 650, f.trace).ok);
    CHECK(f.sys->placeBid(atC, r->id, 600, f.trace).ok);
    CHECK(f.sys->placeBid(atB, r->id, 600, f.trace).ok);
    Bid bids[10];
    int n = f.sys->sortedBids(*r, bids, 10);
    CHECK(n == 3 && bids[0].driverId == atC && bids[1].driverId == atB && bids[2].driverId == atA);
    CHECK(f.sys->placeBid(atA, r->id, 620, f.trace).ok);
    CHECK(r->bidHeap->size() == 4);
    n = f.sys->sortedBids(*r, bids, 10);
    CHECK(n == 3 && bids[2].driverId == atA && bids[2].price == 620);
    CHECK(f.sys->placeBid(atA, r->id, 590, f.trace).code == "BID_TOO_LOW");
    CHECK(f.sys->placeBid(atA, r->id, 1281, f.trace).code == "BID_TOO_HIGH");
}

// Bid heap dry run 2: C bids 600 and B bids 610. C goes offline, so his bid is skipped when
// popped (lazy deletion). Accepting C fails, accepting B works, and the others are told the ride is taken.
void testBidLazyDeletionAndAccept() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int atC = f.addDriver("Driver C", "MINI", 2);
    int atB = f.addDriver("Driver B", "MINI", 1);
    int atA = f.addDriver("Driver A", "MINI", 0);
    Ride* r = f.ride(f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id);
    f.sys->placeBid(atC, r->id, 600, f.trace);
    f.sys->placeBid(atB, r->id, 610, f.trace);
    f.sys->goOffline(atC, f.trace);
    Bid bids[10];
    CHECK(f.sys->sortedBids(*r, bids, 10) == 1 && bids[0].driverId == atB);
    CHECK(f.sys->acceptBid(rider, atC, f.trace).code == "DRIVER_UNAVAILABLE");
    CHECK(f.sys->acceptBid(rider, atA, f.trace).code == "BID_EXPIRED");
    CHECK(f.sys->acceptBid(rider, atB, f.trace).ok);
    CHECK(r->status == RideStatus::DRIVER_ARRIVING && r->driverId == atB && r->fare == 610);
    CHECK(f.driver(atB)->status == DriverStatus::TO_PICKUP && r->bidHeap == NULL);
    CHECK(f.sys->placeBid(atA, r->id, 600, f.trace).code == "RIDE_TAKEN");
    CHECK(f.sys->acceptBid(rider, atB, f.trace).code == "NOT_SEARCHING");
    CHECK(f.sys->searchingQueue().isEmpty());
    CHECK(f.driver(atA)->notifications.getHead() != NULL);
}

void testBidExpires() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int atC = f.addDriver("Driver C", "MINI", 2);
    Ride* r = f.ride(f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id);
    f.sys->placeBid(atC, r->id, 600, f.trace);
    f.sys->advance(29);
    Bid bids[10];
    CHECK(f.sys->sortedBids(*r, bids, 10) == 1);
    f.sys->advance(2);
    CHECK(f.sys->sortedBids(*r, bids, 10) == 0);
    CHECK(f.sys->acceptBid(rider, atC, f.trace).code == "BID_EXPIRED");
    CHECK(f.sys->placeBid(atC, r->id, 600, f.trace).ok);
    CHECK(f.sys->sortedBids(*r, bids, 10) == 1);
}

// raising the fare drops bids below the new price
void testRaiseFare() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int atC = f.addDriver("Driver C", "MINI", 2);
    int atB = f.addDriver("Driver B", "MINI", 1);
    CHECK(f.sys->raiseFare(rider, 700, f.trace).code == "NOT_SEARCHING");
    Ride* r = f.ride(f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id);
    f.sys->placeBid(atC, r->id, 600, f.trace);
    f.sys->placeBid(atB, r->id, 650, f.trace);
    CHECK(f.sys->raiseFare(rider, 640, f.trace).ok);
    Bid bids[10];
    CHECK(f.sys->sortedBids(*r, bids, 10) == 1 && bids[0].driverId == atB);
    CHECK(f.sys->raiseFare(rider, 630, f.trace).code == "FARE_NOT_HIGHER");
    CHECK(f.sys->raiseFare(rider, 1281, f.trace).code == "ABOVE_MAX_FARE");
    CHECK(f.sys->placeBid(atC, r->id, 600, f.trace).code == "BID_TOO_LOW");
    CHECK(f.sys->placeBid(atC, r->id, 640, f.trace).ok);
}

void testRequestExpires() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int atC = f.addDriver("Driver C", "MINI", 2);
    Ride* r = f.ride(f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id);
    f.sys->advance(119);
    CHECK(r->status == RideStatus::SEARCHING);
    f.sys->advance(2);
    CHECK(r->status == RideStatus::EXPIRED && f.sys->accounts().findRider(rider)->activeRideId == -1);
    CHECK(f.sys->placeBid(atC, r->id, 600, f.trace).code == "REQUEST_CLOSED");
    CHECK(f.sys->searchingQueue().isEmpty());
    CHECK(f.sys->requestRide(rider, 0, 5, RideType::MINI, 660, f.trace).ok);
}

void testSkipRequest() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int atC = f.addDriver("Driver C", "MINI", 2);
    Ride* r = f.ride(f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id);
    f.sys->placeBid(atC, r->id, 600, f.trace);
    CHECK(f.sys->skipRequest(atC, r->id, f.trace).ok);
    int ids[10];
    CHECK(f.sys->requestsFor(*f.driver(atC), ids, 10) == 0);
    Bid bids[10];
    CHECK(f.sys->sortedBids(*r, bids, 10) == 0);
    CHECK(f.sys->placeBid(atC, r->id, 600, f.trace).code == "NOT_NEARBY");
}

// accepts the bid of the driver waiting at the pickup, so the car is already there
int acceptedRide(Flow& f, int rider, int driverArea, int& driverId) {
    driverId = f.addDriver("Driver", "MINI", driverArea);
    int rideId = f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id;
    f.sys->placeBid(driverId, rideId, 600, f.trace);
    f.sys->acceptBid(rider, driverId, f.trace);
    return rideId;
}

void testFullTripAndBothRatings() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int driverId = 0;
    int rideId = acceptedRide(f, rider, 2, driverId);
    Ride* r = f.ride(rideId);
    CHECK(f.sys->driverArrived(driverId, f.trace).code == "NOT_THERE_YET");
    CHECK(f.sys->startTrip(driverId, f.trace).code == "WRONG_STATE");
    f.sys->advance(30);
    CHECK(f.driver(driverId)->reachedTarget && f.driver(driverId)->areaId == 0);
    CHECK(f.sys->driverArrived(driverId, f.trace).ok && r->status == RideStatus::ARRIVED);
    CHECK(f.sys->goOffline(driverId, f.trace).code == "ON_RIDE");
    CHECK(f.sys->startTrip(driverId, f.trace).ok && r->status == RideStatus::ON_TRIP);
    CHECK(f.sys->completeTrip(driverId, f.trace).code == "NOT_THERE_YET");
    CHECK(f.sys->rateDriver(rider, rideId, 5, f.trace).code == "NOT_COMPLETED");
    f.sys->advance(200);
    CHECK(f.sys->completeTrip(driverId, f.trace).ok);
    CHECK(r->status == RideStatus::COMPLETED && r->waitSeconds > 0);
    Driver* d = f.driver(driverId);
    CHECK(d->status == DriverStatus::AVAILABLE && d->areaId == 5 && nearlyEqual(d->earnings, 600) && d->trips == 1);
    CHECK(d->history.size() == 1 && f.sys->accounts().findRider(rider)->history.size() == 1);
    CHECK(f.sys->rateDriver(rider, rideId, 0, f.trace).code == "INVALID_RATING");
    CHECK(f.sys->rateDriver(rider, rideId, 4, f.trace).ok);
    CHECK(f.sys->rateDriver(rider, rideId, 5, f.trace).code == "ALREADY_RATED");
    CHECK(d->rating == 400 && f.sys->accounts().leaderboard().contains(400, driverId));
    CHECK(f.sys->rateRider(driverId + 1, rideId, 5, f.trace).code == "RIDE_NOT_FOUND");
    CHECK(f.sys->rateRider(driverId, rideId, 5, f.trace).ok);
    CHECK(f.sys->rateRider(driverId, rideId, 3, f.trace).code == "ALREADY_RATED");
    Rider* rd = f.sys->accounts().findRider(rider);
    CHECK(rd->ratingCount == 1 && nearlyEqual(rd->ratingSum, 5) && r->riderRating == 5);
}

void testCancelRules() {
    Flow f(true);
    int rider = f.addRider("Ali");
    CHECK(f.sys->cancelByRider(rider, "Changed my mind", f.trace).code == "NO_ACTIVE_RIDE");
    int first = f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id;
    CHECK(f.sys->cancelByRider(rider, "   ", f.trace).code == "MISSING_FIELD");
    CHECK(f.sys->cancelByRider(rider, string(121, 'x'), f.trace).code == "INVALID_REASON");
    CHECK(f.sys->cancelByRider(rider, "Changed my mind", f.trace).ok);
    Ride* r1 = f.ride(first);
    CHECK(r1->status == RideStatus::CANCELLED && r1->cancelledBy == Role::RIDER && r1->cancelReason == "Changed my mind");
    CHECK(f.sys->accounts().findRider(rider)->cancelCount == 1 && f.sys->searchingQueue().isEmpty());

    int driverId = 0;
    int second = acceptedRide(f, rider, 2, driverId);
    CHECK(f.sys->cancelByDriver(driverId, "Car problem", f.trace).ok);
    CHECK(f.ride(second)->status == RideStatus::CANCELLED && f.ride(second)->cancelledBy == Role::DRIVER);
    CHECK(f.driver(driverId)->status == DriverStatus::AVAILABLE && f.driver(driverId)->cancelCount == 1);
    CHECK(f.sys->cancelByDriver(driverId, "Car problem", f.trace).code == "NO_ACTIVE_RIDE");

    int third = f.sys->requestRide(rider, 0, 5, RideType::MINI, 600, f.trace).id;
    f.sys->placeBid(driverId, third, 600, f.trace);
    f.sys->acceptBid(rider, driverId, f.trace);
    f.sys->advance(30);
    f.sys->driverArrived(driverId, f.trace);
    f.sys->startTrip(driverId, f.trace);
    CHECK(f.sys->cancelByRider(rider, "Too slow", f.trace).code == "CANCEL_NOT_ALLOWED");
    CHECK(f.sys->cancelByDriver(driverId, "Too far", f.trace).code == "CANCEL_NOT_ALLOWED");
}

void testDriverOnlineRules() {
    Flow f(true);
    int pending = f.sys->accounts().registerDriver("New", "03009990001", "secret1", "MINI", "NEW1", 0, 6, false).id;
    CHECK(f.sys->goOnline(pending, 0, f.trace).code == "NOT_APPROVED");
    f.sys->rejectDriver(pending, "Documents missing", f.trace);
    CHECK(f.sys->goOnline(pending, 0, f.trace).code == "REJECTED");
    int rider = f.addRider("Ali");
    int driverId = 0;
    acceptedRide(f, rider, 2, driverId);
    CHECK(f.sys->goOnline(driverId, 99, f.trace).code == "INVALID_AREA");
    int other = f.addRider("Sara");
    int open = f.sys->requestRide(other, 0, 5, RideType::MINI, 600, f.trace).id;
    int ids[10];
    CHECK(f.sys->requestsFor(*f.driver(driverId), ids, 10) == 0);
    CHECK(f.sys->placeBid(driverId, open, 600, f.trace).code == "NOT_AVAILABLE");
}

void testRestartKeepsData() {
    int rider = 0;
    int driverId = 0;
    int doneRide = 0;
    int openRide = 0;
    {
        Flow f(true);
        rider = f.addRider("Ali");
        doneRide = acceptedRide(f, rider, 2, driverId);
        f.sys->advance(30);
        f.sys->driverArrived(driverId, f.trace);
        f.sys->startTrip(driverId, f.trace);
        f.sys->advance(200);
        f.sys->completeTrip(driverId, f.trace);
        f.sys->rateDriver(rider, doneRide, 5, f.trace);
        f.sys->rateRider(driverId, doneRide, 4, f.trace);
        openRide = f.sys->requestRide(rider, 5, 0, RideType::MINI, 600, f.trace).id;
    }
    Flow g(false);
    CHECK(g.sys->rideCount() == 2);
    Ride* done = g.ride(doneRide);
    CHECK(done->status == RideStatus::COMPLETED && done->rating == 5 && done->riderRating == 4 && done->fare == 600);
    CHECK(done->bidCount == 1 && done->bids[0].driverId == driverId && done->estimatedFare == 640);
    CHECK(g.ride(openRide)->status == RideStatus::CANCELLED && g.ride(openRide)->cancelReason == "Server restarted");
    Rider* rd = g.sys->accounts().findRider(rider);
    CHECK(rd->history.size() == 2 && rd->history.getHead()->value == openRide && rd->ratingCount == 1);
    CHECK(g.driver(driverId)->status == DriverStatus::OFFLINE && g.driver(driverId)->rating == 500);
    CHECK(g.sys->searchingQueue().isEmpty());
    CHECK(g.sys->requestRide(rider, 0, 1, RideType::MINI, 200, g.trace).id == openRide + 1);
}

// starts a trip A -> F with a driver already waiting at A
int startTripFromA(Flow& f, int& driverId) {
    int rider = f.addRider("Ali");
    int rideId = acceptedRide(f, rider, 0, driverId);
    f.sys->driverArrived(driverId, f.trace);
    f.sys->startTrip(driverId, f.trace);
    return rideId;
}

bool tripHasNode(Ride* r, int node) {
    for (int i = 0; i < r->tripCount; i++) {
        if (r->tripNodes[i] == node) return true;
    }
    return false;
}

void testRoadBlockReroutesAndUndo() {
    Flow f(true);
    int driverId = 0;
    Ride* r = f.ride(startTripFromA(f, driverId));
    CHECK(r->status == RideStatus::ON_TRIP && tripHasNode(r, 4));
    f.sys->advance(5);
    DSTrace trace;
    CHECK(f.sys->setBlocked(3, 4, true, trace).ok);
    CHECK(traceHas(trace, "re-routed"));
    CHECK(!tripHasNode(r, 4) && r->tripNodes[r->tripCount - 1] == 5);
    CHECK(f.sys->undoStack().size() == 1);
    CHECK(f.sys->setBlocked(3, 4, true, trace).message == "Road already blocked");
    CHECK(f.sys->undoStack().size() == 1);
    CHECK(f.sys->undoRoadChange(trace).ok);
    CHECK(f.sys->map().graph().isUsable(f.sys->map().graph().findRoad(3, 4)));
    CHECK(f.sys->undoRoadChange(trace).code == "NOTHING_TO_UNDO");
    f.sys->advance(300);
    CHECK(f.sys->completeTrip(driverId, f.trace).ok);
}

// Stack dry run in the app: traffic on A-C, block B-D, then undo twice (last change first)
void testRoadUndoOrder() {
    Flow f(true);
    DSTrace trace;
    const Graph& g = f.sys->map().graph();
    int ac = g.findRoad(0, 2);
    int bd = g.findRoad(1, 3);
    CHECK(f.sys->setTraffic(0, 2, 3, trace).ok);
    CHECK(f.sys->setBlocked(1, 3, true, trace).ok);
    RoadChange top;
    CHECK(f.sys->undoStack().peek(top) && top.roadId == bd);
    CHECK(f.sys->undoRoadChange(trace).ok);
    CHECK(g.isUsable(bd) && g.getRoad(ac).trafficFactor == 3);
    CHECK(f.sys->undoRoadChange(trace).ok);
    CHECK(g.getRoad(ac).trafficFactor == 1);
    CHECK(f.sys->undoStack().isEmpty());
}

void testRoadBlockCancelsUnreachableTrip() {
    Flow f(true);
    int driverId = 0;
    Ride* r = f.ride(startTripFromA(f, driverId));
    f.sys->advance(5);
    CHECK(f.sys->setBlocked(3, 5, true, f.trace).ok);
    CHECK(r->status == RideStatus::ON_TRIP);
    CHECK(f.sys->setBlocked(4, 5, true, f.trace).ok);
    CHECK(r->status == RideStatus::CANCELLED && r->cancelReason == "Destination unreachable due to road block");
    CHECK(f.driver(driverId)->status == DriverStatus::AVAILABLE);
    int rider2 = f.addRider("Sara");
    CHECK(requestAtEstimate(f, rider2, 0, 5, RideType::MINI).code == "UNREACHABLE");
    f.sys->undoRoadChange(f.trace);
    CHECK(requestAtEstimate(f, rider2, 0, 5, RideType::MINI).ok);
}

void testRoadValidation() {
    Flow f(true);
    DSTrace trace;
    CHECK(f.sys->setTraffic(-1, 2, 2, trace).code == "INVALID_AREA");
    CHECK(f.sys->setTraffic(0, 2, 0, trace).code == "INVALID_TRAFFIC");
    CHECK(f.sys->setTraffic(0, 2, -2, trace).code == "INVALID_TRAFFIC");
    CHECK(f.sys->setTraffic(0, 2, 3.5, trace).code == "INVALID_TRAFFIC");
    CHECK(f.sys->setTraffic(0, 5, 2, trace).code == "ROAD_NOT_FOUND");
    CHECK(f.sys->setBlocked(0, 5, true, trace).code == "ROAD_NOT_FOUND");
    CHECK(f.sys->setTraffic(0, 2, 1, trace).message == "Traffic is already x1");
    CHECK(f.sys->setBlocked(0, 2, false, trace).message == "Road already open");
    CHECK(f.sys->undoStack().isEmpty());
}

void testRoadsSurviveRestart() {
    {
        Flow f(true);
        f.sys->setTraffic(0, 2, 2, f.trace);
        f.sys->setBlocked(1, 3, true, f.trace);
    }
    Flow g(false);
    const Graph& graph = g.sys->map().graph();
    CHECK(graph.getRoad(graph.findRoad(0, 2)).trafficFactor == 2);
    CHECK(!graph.isUsable(graph.findRoad(1, 3)));
    CHECK(g.sys->undoStack().isEmpty());
}

// Nearby driver dry run: radius 5 km from A. MINI drivers at C (2 km), B (3 km) and D (8 km),
// a BIKE at C and an offline MINI at A. Only C and B are close enough, nearest first.
void testNearbyDriverSearch() {
    Flow f(true);
    f.setRadius(5);
    int atC = f.addDriver("Mini C", "MINI", 2);
    int atB = f.addDriver("Mini B", "MINI", 1);
    f.addDriver("Mini D", "MINI", 3);
    int bike = f.addDriver("Bike C", "BIKE", 2);
    int offline = f.addDriver("Offline A", "MINI", 0);
    f.sys->goOffline(offline, f.trace);
    double dist[MAX_NODES];
    int ids[MAX_NEARBY];
    double kms[MAX_NEARBY];
    int found = f.sys->findNearbyDrivers(0, RideType::MINI, false, dist, ids, kms, MAX_NEARBY, &f.trace);
    CHECK(found == 2);
    CHECK(ids[0] == atC && nearlyEqual(kms[0], 2) && ids[1] == atB && nearlyEqual(kms[1], 3));
    CHECK(f.sys->findNearbyDrivers(0, RideType::MINI, false, dist, ids, kms, 1, NULL) == 1 && ids[0] == atC);
    CHECK(f.sys->findNearbyDrivers(0, RideType::AC, false, dist, ids, kms, MAX_NEARBY, NULL) == 0);
    found = f.sys->findNearbyDrivers(0, RideType::MINI, true, dist, ids, kms, MAX_NEARBY, NULL);
    CHECK(found == 3 && (ids[0] == bike || ids[1] == bike));
    CHECK(nearlyEqual(dist[5], 13));
}

void testDemoToolsRunByThemselves() {
    Flow f(true);
    Settings wide = f.sys->settings();
    wide.searchRadiusKm = 20;
    CHECK(f.sys->setSettings(wide).ok);
    wide.minFarePercent = 10;
    CHECK(f.sys->setSettings(wide).code == "INVALID_SETTING");
    CHECK(f.sys->addDemoDrivers(0, f.trace).code == "INVALID_COUNT");
    CHECK(f.sys->addDemoDrivers(21, f.trace).code == "INVALID_COUNT");
    CHECK(f.sys->addDemoDrivers(20, f.trace).id == 20);
    CHECK(f.sys->addDemoRides(5, f.trace).id == 5);
    for (int i = 0; i < 120; i++) f.sys->advance(5);
    int completed = 0;
    int rated = 0;
    for (int i = 0; i < f.sys->rideCount(); i++) {
        if (f.sys->rideAt(i)->status == RideStatus::COMPLETED) completed++;
        if (f.sys->rideAt(i)->rating > 0) rated++;
    }
    CHECK(completed == 5 && rated == 5);
    CHECK(f.sys->accounts().leaderboard().isValidAVL());
    CHECK(f.sys->activeRides().isEmpty() && f.sys->searchingQueue().isEmpty());
}

void testSettingsSavedAndValidated() {
    {
        Flow f(true);
        CHECK(nearlyEqual(f.sys->settings().searchRadiusKm, 8.0));
        Settings s = f.sys->settings();
        s.minFarePercent = 90;
        s.perKmFare[(int)RideType::MINI] = 50;
        CHECK(f.sys->setSettings(s).ok);
        s.searchRadiusKm = 0;
        CHECK(f.sys->setSettings(s).code == "INVALID_SETTING");
        CHECK(nearlyEqual(f.sys->settings().searchRadiusKm, 8.0));
    }
    Flow g(false);
    CHECK(g.sys->settings().minFarePercent == 90 && g.sys->settings().perKmFare[(int)RideType::MINI] == 50);
    double km = 0;
    CHECK(g.sys->estimateFare(0, 5, RideType::MINI, km, NULL) == 120 + 50 * 13);
    writeRawFile("build/rs_settings.json", "{\"minFarePercent\": 5}");
    Flow h(false);
    CHECK(h.sys->settings().minFarePercent == MIN_FARE_PERCENT);
}

DriverInfo sampleDriver(string name, string phone, string plate) {
    DriverInfo info;
    info.name = name;
    info.phone = phone;
    info.password = "driver1";
    info.vehicleType = "MINI";
    info.plate = plate;
    info.homeArea = 2;
    info.cnic = "4210112345671";
    info.vehicleModel = "Suzuki Alto";
    info.vehicleColor = "White";
    return info;
}

void testAdminCreateAndEditDriver() {
    resetAccountFiles("build/acc_");
    Accounts a;
    a.setDataFolder("build/acc_");
    OpResult made = a.createDriver(sampleDriver("Bilal", "03111111111", "KHI1"), 30, false, true);
    CHECK(made.ok && a.findDriver(made.id)->status == DriverStatus::OFFLINE);
    CHECK(a.findDriver(made.id)->cnic == "42101-1234567-1" && a.pendingDrivers().isEmpty());
    int omar = a.createDriver(sampleDriver("Omar", "03122222222", "KHI2"), 30, false, true).id;
    DriverInfo bad = sampleDriver("Bilal", "03133333333", "KHI3");
    bad.cnic = "42101-123";
    CHECK(a.createDriver(bad, 30, false, true).code == "INVALID_CNIC");
    DriverInfo edit = sampleDriver("Bilal Ahmed", "03111111111", "KHI2");
    edit.password = "";
    CHECK(a.updateDriver(made.id, edit, 30).code == "DUPLICATE_PLATE");
    edit.plate = "KHI1";
    edit.phone = "03122222222";
    edit.password = "newpass1";
    CHECK(a.updateDriver(made.id, edit, 30).code == "DUPLICATE_PHONE");
    edit.phone = "03155555555";
    edit.password = "";
    CHECK(a.updateDriver(made.id, edit, 30).code == "PASSWORD_REQUIRED");
    edit.password = "newpass1";
    edit.plate = "khi 77";
    CHECK(a.updateDriver(made.id, edit, 30).ok);
    CHECK(a.findDriver(made.id)->name == "Bilal Ahmed" && a.findDriver(made.id)->plate == "KHI77");
    CHECK(a.createDriver(sampleDriver("Usman", "03111111111", "KHI1"), 30, false, true).ok);
    string token;
    Role role = Role::NONE;
    int id = 0;
    CHECK(a.login("03155555555", "newpass1", token, role, id).ok && id == made.id);
    CHECK(a.updateDriver(99, edit, 30).httpStatus == 404 && omar > 0);
}

void testAdminSuspendDriver() {
    Flow f(true);
    int driverId = f.addDriver("Bilal", "MINI", 1);
    CHECK(f.sys->accounts().setSuspended(driverId, true).ok);
    CHECK(f.driver(driverId)->status == DriverStatus::SUSPENDED);
    CHECK(f.sys->goOnline(driverId, 1, f.trace).code == "SUSPENDED");
    CHECK(f.sys->accounts().setSuspended(driverId, false).ok && f.driver(driverId)->status == DriverStatus::OFFLINE);
    CHECK(f.sys->accounts().setSuspended(driverId, false).code == "NOT_SUSPENDED");
    CHECK(f.sys->goOnline(driverId, 1, f.trace).ok);
    int pendingId = f.sys->accounts().registerDriver("Omar", f.nextPhone(), "secret1", "AC", "KHI900", 0, 6, false).id;
    CHECK(f.sys->accounts().setSuspended(pendingId, true).code == "NOT_APPROVED");
    int rider = f.addRider("Ali");
    int busy = 0;
    acceptedRide(f, rider, 2, busy);
    CHECK(f.sys->accounts().setSuspended(busy, true).code == "ON_TRIP");
}

void testAdminDeleteDriver() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int busy = 0;
    acceptedRide(f, rider, 2, busy);
    DSTrace trace;
    CHECK(f.sys->accounts().deleteDriver(busy, trace).code == "ON_TRIP");
    int idle = f.addDriver("Omar", "AC", 3);
    string plate = f.driver(idle)->plate;
    string phone = f.driver(idle)->phone;
    string token;
    Role role = Role::NONE;
    int id = 0;
    CHECK(f.sys->accounts().login(phone, "secret1", token, role, id).ok);
    CHECK(f.sys->accounts().deleteDriver(idle, trace).ok);
    CHECK(f.driver(idle) == NULL && f.driver(busy) != NULL && f.sys->accounts().driverCount() == 1);
    CHECK(f.sys->accounts().checkSession(token, role, id) != SessionCheck::OK);
    CHECK(f.sys->accounts().registerDriver("Usman", phone, "secret1", "AC", plate, 0, 6, false).ok);
    CHECK(f.sys->accounts().deleteDriver(idle, trace).httpStatus == 404);
}

void testAdminRiderCrud() {
    Flow f(true);
    int ali = f.addRider("Ali");
    int sara = f.addRider("Sara");
    string saraPhone = f.sys->accounts().findRider(sara)->phone;
    CHECK(f.sys->accounts().updateRider(ali, "Ali Raza", saraPhone, "secret2").code == "DUPLICATE_PHONE");
    CHECK(f.sys->accounts().updateRider(ali, "Ali Raza", "03009998887", "").code == "PASSWORD_REQUIRED");
    CHECK(f.sys->accounts().updateRider(ali, "Ali Raza", "03009998887", "secret2").ok);
    string token;
    Role role = Role::NONE;
    int id = 0;
    CHECK(f.sys->accounts().login("03009998887", "secret2", token, role, id).ok);
    CHECK(f.sys->accounts().setRiderBlocked(ali, true).ok);
    CHECK(f.sys->accounts().checkSession(token, role, id) != SessionCheck::OK);
    CHECK(f.sys->accounts().login("03009998887", "secret2", token, role, id).code == "BLOCKED");
    CHECK(f.sys->accounts().setRiderBlocked(ali, false).ok);
    CHECK(f.sys->accounts().login("03009998887", "secret2", token, role, id).ok);
    int driverId = 0;
    acceptedRide(f, sara, 2, driverId);
    DSTrace trace;
    CHECK(f.sys->accounts().setRiderBlocked(sara, true).code == "ACTIVE_RIDE");
    CHECK(f.sys->accounts().deleteRider(sara, trace).code == "ACTIVE_RIDE");
    CHECK(f.sys->accounts().deleteRider(ali, trace).ok && f.sys->accounts().findRider(ali) == NULL);
    CHECK(f.sys->accounts().findRider(sara) != NULL && f.sys->accounts().riderCount() == 1);
    CHECK(f.sys->accounts().registerRider("New", "03009998887", "secret1", false).ok);
}

void testResetDemoData() {
    Flow f(true);
    int rider = f.addRider("Ali");
    int driverId = 0;
    acceptedRide(f, rider, 2, driverId);
    f.sys->setBlocked(0, 2, true, f.trace);
    int other = f.addRider("Sara");
    f.sys->requestRide(other, 1, 3, RideType::MINI, 300, f.trace);
    CHECK(f.sys->rideCount() == 2);
    CHECK(f.sys->resetRides(f.trace).id == 2);
    CHECK(f.sys->rideCount() == 0 && f.sys->activeRides().isEmpty() && f.sys->searchingQueue().isEmpty());
    CHECK(f.sys->events().isEmpty());
    CHECK(f.driver(driverId)->status == DriverStatus::AVAILABLE && f.driver(driverId)->rideId == -1);
    CHECK(f.driver(driverId)->history.isEmpty() && f.sys->accounts().findRider(rider)->activeRideId == -1);
    CHECK(f.sys->accounts().riderCount() == 2 && f.sys->accounts().driverCount() == 1);
    CHECK(!f.sys->map().graph().isUsable(f.sys->map().graph().findRoad(0, 2)));
    CHECK(f.sys->requestRide(rider, 0, 1, RideType::MINI, 300, f.trace).id == 1001);
}

void testCorruptedRidesFile() {
    resetRideFiles("build/rs_");
    writeRawFile("build/rs_rides.json", "[{\"id\": 1001, \"riderId\": 1, oops");
    Flow f(false);
    CHECK(f.sys->rideCount() == 0);
    CHECK(Storage::fileExists("build/rs_rides.json.bad"));
    int rider = f.addRider("Ali");
    CHECK(requestAtEstimate(f, rider, 0, 1, RideType::MINI).ok);
}

void testTraceCap() {
    DSTrace t;
    for (int i = 0; i < 250; i++) t.add("X", "op", "O(1)", "entry");
    CHECK(t.size() == MAX_TRACE);
    CHECK(t.isTruncated());
    t.clear();
    CHECK(t.size() == 0 && !t.isTruncated() && t.getHead() == NULL);
}

int main() {
    runTest("graph_add_nodes_and_edges", testGraphAddNodesAndEdges);
    runTest("graph_rejects_bad_edges", testGraphRejectsBadEdges);
    runTest("graph_traffic_and_blocking", testGraphTrafficAndBlocking);
    runTest("graph_empty_and_invalid", testGraphEmptyAndInvalid);
    runTest("heap_push_pop_order", testHeapPushPopOrder);
    runTest("heap_empty_and_single", testHeapEmptyAndSingle);
    runTest("heap_duplicates_and_negatives", testHeapDuplicatesAndNegatives);
    runTest("heap_large_10k", testHeapLarge10k);
    runTest("dijkstra_case1_basic", testDijkstraCase1Basic);
    runTest("dijkstra_case2_blocked_edge", testDijkstraCase2BlockedEdge);
    runTest("dijkstra_case3_unreachable", testDijkstraCase3Unreachable);
    runTest("dijkstra_case4_traffic", testDijkstraCase4Traffic);
    runTest("dijkstra_same_node_and_invalid", testDijkstraSameNodeAndInvalid);
    runTest("dijkstra_all_distances", testDijkstraAllDistances);
    runTest("dijkstra_trace_steps", testDijkstraTraceSteps);
    runTest("learn_dijkstra_examples", testLearnDijkstraExamples);
    runTest("learn_heap_examples", testLearnHeapExamples);
    runTest("learn_avl_examples", testLearnAvlExamples);
    runTest("learn_bfs_examples", testLearnBfsExamples);
    runTest("learn_trie_examples", testLearnTrieExamples);
    runTest("learn_hash_example", testLearnHashExample);
    runTest("learn_linear_examples", testLearnLinearExamples);
    runTest("queue_case1_fifo", testQueueCase1Fifo);
    runTest("queue_case2_cancel_by_id", testQueueCase2CancelById);
    runTest("queue_case3_empty_and_single", testQueueCase3EmptyAndSingle);
    runTest("queue_large_10k", testQueueLarge10k);
    runTest("bfs_hops_and_reachability", testBfsHopsAndReachability);
    runTest("bfs_blocked_roads_disconnect", testBfsBlockedRoadsDisconnect);
    runTest("hash_insert_find_erase", testHashInsertFindErase);
    runTest("hash_negatives_and_counters", testHashNegativesAndCounters);
    runTest("hash_rehash_10k", testHashRehash10k);
    runTest("hash_many_collisions", testHashManyCollisions);
    runTest("stack_push_pop_order", testStackPushPopOrder);
    runTest("stack_empty_and_large", testStackEmpty);
    runTest("stack_undo_two_blocks", testStackUndoTwoBlocks);
    runTest("trie_case1_shared_prefix", testTrieCase1SharedPrefix);
    runTest("trie_case2_case_insensitive", testTrieCase2CaseInsensitive);
    runTest("trie_case3_no_match", testTrieCase3NoMatch);
    runTest("trie_edge_inputs", testTrieEdgeInputs);
    runTest("trie_limit_and_dedupe", testTrieLimitAndDedupe);
    runTest("trie_branch_view", testTrieBranchView);
    runTest("avl_case1_rr", testAvlCase1RR);
    runTest("avl_case2_ll", testAvlCase2LL);
    runTest("avl_case3_lr", testAvlCase3LR);
    runTest("avl_case4_rl", testAvlCase4RL);
    runTest("avl_duplicate_ratings", testAvlDuplicateRatings);
    runTest("avl_delete_and_update", testAvlDeleteAndUpdate);
    runTest("avl_large_stays_balanced", testAvlLargeStaysBalanced);
    runTest("avl_range_query", testAvlRangeQuery);
    runTest("list_push_front_newest_first", testListPushFrontNewestFirst);
    runTest("list_remove_and_empty", testListRemoveAndEmpty);
    runTest("list_large", testListLarge);
    runTest("citymap_loads_valid_json", testCityMapLoadsValidJson);
    runTest("citymap_rejects_bad_files", testCityMapRejectsBadFiles);
    runTest("citymap_real_karachi_file", testCityMapRealKarachiFile);
    runTest("models_fare_and_ride_type", testModelsFareAndRideType);
    runTest("event_order_ties", testEventOrderTies);
    runTest("surge_multiplier_steps", testSurgeMultiplierSteps);
    runTest("surge_bfs_two_hops", testSurgeBfsTwoHops);
    runTest("storage_save_and_reload", testStorageSaveAndReload);
    runTest("storage_missing_file", testStorageMissingFile);
    runTest("storage_corrupted_file", testStorageCorruptedFile);
    runTest("storage_recovers_tmp_file", testStorageRecoversTmpFile);
    runTest("accounts_register_rider", testAccountsRegisterRider);
    runTest("accounts_register_driver", testAccountsRegisterDriver);
    runTest("accounts_login_and_sessions", testAccountsLoginAndSessions);
    runTest("accounts_approval_queue", testAccountsApprovalQueue);
    runTest("accounts_save_and_reload", testAccountsSaveAndReload);
    runTest("accounts_bad_data_files", testAccountsBadDataFiles);
    runTest("ride_system_clock", testRideSystemClock);
    runTest("request_fare_limits", testRequestFareLimits);
    runTest("request_goes_to_nearby_drivers", testRequestGoesToNearbyDrivers);
    runTest("bids_sorted_by_price", testBidsSortedByPrice);
    runTest("bid_lazy_deletion_and_accept", testBidLazyDeletionAndAccept);
    runTest("bid_expires", testBidExpires);
    runTest("raise_fare", testRaiseFare);
    runTest("request_expires", testRequestExpires);
    runTest("skip_request", testSkipRequest);
    runTest("full_trip_and_both_ratings", testFullTripAndBothRatings);
    runTest("cancel_rules", testCancelRules);
    runTest("driver_online_rules", testDriverOnlineRules);
    runTest("restart_keeps_data", testRestartKeepsData);
    runTest("road_block_reroutes_and_undo", testRoadBlockReroutesAndUndo);
    runTest("road_undo_order", testRoadUndoOrder);
    runTest("road_block_cancels_unreachable_trip", testRoadBlockCancelsUnreachableTrip);
    runTest("road_validation", testRoadValidation);
    runTest("roads_survive_restart", testRoadsSurviveRestart);
    runTest("nearby_driver_search", testNearbyDriverSearch);
    runTest("demo_tools_run_by_themselves", testDemoToolsRunByThemselves);
    runTest("settings_saved_and_validated", testSettingsSavedAndValidated);
    runTest("admin_create_and_edit_driver", testAdminCreateAndEditDriver);
    runTest("admin_suspend_driver", testAdminSuspendDriver);
    runTest("admin_delete_driver", testAdminDeleteDriver);
    runTest("admin_rider_crud", testAdminRiderCrud);
    runTest("reset_demo_data", testResetDemoData);
    runTest("corrupted_rides_file", testCorruptedRidesFile);
    runTest("trace_cap", testTraceCap);

    cout << endl << passedTests << " passed, " << failedTests << " failed, " << passedTests + failedTests << " total" << endl;
    if (failedTests > 0) return 1;
    return 0;
}
