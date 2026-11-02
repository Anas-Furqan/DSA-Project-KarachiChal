#include "core/LearnExamples.h"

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
