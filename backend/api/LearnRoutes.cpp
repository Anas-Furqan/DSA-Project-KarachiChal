#include "api/JsonUtil.h"

#include "api/Server.h"
#include "core/LearnExamples.h"

using namespace std;

// Pseudo-code lines of the Dijkstra entry in frontend/js/learn/catalog.js
const int DIJKSTRA_LINE_SKIP = 4;
const int DIJKSTRA_LINE_STOP = 5;
const int DIJKSTRA_LINE_CHECK = 7;
const int DIJKSTRA_LINE_RELAX = 8;

json graphJson(const Graph& g) {
    json nodes = json::array();
    for (int i = 0; i < g.nodeCount(); i++) {
        json n;
        n["id"] = i;
        n["name"] = g.getNode(i).name;
        n["row"] = g.getNode(i).lat;
        n["col"] = g.getNode(i).lng;
        nodes.push_back(n);
    }
    json roads = json::array();
    for (int i = 0; i < g.roadCount(); i++) {
        const Road& r = g.getRoad(i);
        json road;
        road["id"] = r.id;
        road["from"] = r.from;
        road["to"] = r.to;
        road["km"] = r.baseKm;
        road["traffic"] = r.trafficFactor;
        road["blocked"] = r.blocked;
        roads.push_back(road);
    }
    json data;
    data["nodes"] = nodes;
    data["roads"] = roads;
    return data;
}

// one step per heap pop, exactly the rows of the tables in docs/DRY_RUNS.md
json dijkstraJson(const Graph& g, int src, int dst) {
    DijkstraTrace t;
    Dijkstra::traceSteps(g, src, dst, t);
    json steps = json::array();
    for (int i = 0; i < t.stepCount; i++) {
        const DijkstraStep& s = t.steps[i];
        json heap = json::array();
        for (int k = 0; k < s.heapCount; k++) {
            json item;
            item["node"] = s.heap[k].value;
            item["dist"] = s.heap[k].key;
            heap.push_back(item);
        }
        json relaxed = json::array();
        for (int k = 0; k < s.relaxCount; k++) {
            json r;
            r["from"] = s.relaxed[k].from;
            r["to"] = s.relaxed[k].to;
            r["old"] = s.relaxed[k].oldDist;
            r["new"] = s.relaxed[k].newDist;
            relaxed.push_back(r);
        }
        json distances = json::array();
        for (int k = 0; k < g.nodeCount(); k++) distances.push_back(s.dist[k]);
        int line = DIJKSTRA_LINE_CHECK;
        if (s.stale) {
            line = DIJKSTRA_LINE_SKIP;
        } else if (s.popped == dst) {
            line = DIJKSTRA_LINE_STOP;
        } else if (s.relaxCount > 0) {
            line = DIJKSTRA_LINE_RELAX;
        }
        json step;
        step["line"] = line;
        step["text"] = s.explanation;
        step["popped"] = s.popped;
        step["dist"] = s.poppedDist;
        step["stale"] = s.stale;
        step["heap"] = heap;
        step["distances"] = distances;
        step["relaxed"] = relaxed;
        steps.push_back(step);
    }
    json path = json::array();
    for (int i = 0; i < t.result.nodeCount; i++) path.push_back(t.result.nodes[i]);
    json data = graphJson(g);
    data["from"] = src;
    data["to"] = dst;
    data["steps"] = steps;
    data["found"] = t.result.found;
    data["distanceKm"] = t.result.distance;
    data["path"] = path;
    return data;
}

bool readSource(const Request& req, bool& example, Response& res) {
    string source = paramOrEmpty(req, "source");
    if (source.empty() || source == "example") {
        example = true;
    } else if (source == "live") {
        example = false;
    } else {
        sendError(res, 400, "INVALID_FIELD", "source must be live or example");
        return false;
    }
    return true;
}

bool readCase(const Request& req, int maxCase, int& caseNo, Response& res) {
    caseNo = 1;
    if (paramOrEmpty(req, "case").empty()) return true;
    if (!readIntParam(req, "case", caseNo, res)) return false;
    if (caseNo < 1 || caseNo > maxCase) {
        sendError(res, 400, "INVALID_FIELD", "case must be 1 to " + to_string(maxCase));
        return false;
    }
    return true;
}

void ApiServer::getLearnDijkstra(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    json data;
    if (example) {
        int caseNo = 1;
        if (!readCase(req, 4, caseNo, res)) return;
        Graph g;
        int src = 0;
        int dst = 0;
        string title;
        exampleDijkstraCase(caseNo, g, src, dst, title);
        data = dijkstraJson(g, src, dst);
        data["input"] = title + " (docs/DRY_RUNS.md section 1)";
    } else {
        int from = 0;
        int to = 0;
        if (!readIntParam(req, "from", from, res) || !readIntParam(req, "to", to, res)) return;
        const CityMap& cityMap = sys.map();
        if (!checkArea(cityMap, from, "from", res) || !checkArea(cityMap, to, "to", res)) return;
        data = dijkstraJson(cityMap.graph(), from, to);
        data["input"] = "Live map: " + cityMap.areaName(from) + " to " + cityMap.areaName(to) + ", with today's traffic and blocks";
    }
    data["example"] = example;
    DSTrace trace;
    trace.add("Dijkstra", "traceSteps", "O((V+E) log V)", to_string(data["steps"].size()) + " heap pops recorded");
    sys.log().addAll(trace, "learn");
    sendOk(res, data, trace);
}
