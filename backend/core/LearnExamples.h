#pragma once
#include "ds/Graph.h"
#include "ds/StepLog.h"

using namespace std;

// The small hand-traceable inputs of docs/DRY_RUNS.md. The tests and the Learning Mode
// "small example" both use these, so the screen always matches the paper.

// A-B 4, A-C 2, B-C 1, B-D 5, C-D 8, C-E 10, D-E 2, D-F 6, E-F 3.
// lat / lng are only drawing positions (row, column) for the Learning Mode picture.
void buildExampleGraph(Graph& g);

// Dijkstra cases 1 to 4: sets up the graph for that case and returns the source and target.
bool exampleDijkstraCase(int caseNo, Graph& g, int& src, int& dst, string& title);

// Heap cases from DRY_RUNS.md section 2: 1 = push 5, 3, 8, 1, 9, 2 then pop all; 2 = equal and negative keys.
bool exampleHeapCase(int caseNo, StepLog& log, string& title);

// Bid heap cases from DRY_RUNS.md section 6.
bool exampleBidCase(int caseNo, StepLog& log, string& title);

// AVL cases from DRY_RUNS.md section 5: 1 RR, 2 LL, 3 LR, 4 RL, 5 range query 4.00 to 4.50.
bool exampleAvlCase(int caseNo, StepLog& log, string& title);

// BFS from A on the section 1 graph: case 1 within 2 hops (like surge), case 2 with no limit.
bool exampleBfsCase(int caseNo, StepLog& log, string& title);

// Trie cases from DRY_RUNS.md section 4: 1 "gul", 2 "CLIF", 3 "gux".
bool exampleTrieCase(int caseNo, StepLog& log, string& title);

// Hash table case from DRY_RUNS.md section 10: four phones, a collision, a rehash, an update and two finds.
void exampleHashCase(StepLog& log, string& title);

// Queue cases: 1 to 3 from DRY_RUNS.md section 3, 4 = the approval queue of section 8.
bool exampleQueueCase(int caseNo, StepLog& log, string& title);

// Stack case 1 from DRY_RUNS.md section 7: block D-E and B-D, then undo three times.
void exampleStackCase(StepLog& log, string& title);

// Linked list case from DRY_RUNS.md section 11: three rides pushed at the front, then read.
void exampleListCase(StepLog& log, string& title);

// Nearby driver search from DRY_RUNS.md section 6: pickup A on the example graph.
void exampleNearbyCase(StepLog& log, string& title);
