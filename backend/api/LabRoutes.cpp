#include "api/JsonUtil.h"

#include "api/Server.h"

using namespace std;

void ApiServer::getMap(const Request&, Response& res) {
    const Graph& g = sys.map().graph();
    json areas = json::array();
    json roads = json::array();
    for (int i = 0; i < g.nodeCount(); i++) {
        const Area& a = g.getNode(i);
        json area;
        area["id"] = a.id;
        area["name"] = a.name;
        area["lat"] = a.lat;
        area["lng"] = a.lng;
        area["degree"] = g.degree(i);
        areas.push_back(area);
    }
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
    DSTrace trace;
    trace.add("Graph", "adjacencyList", "O(V+E)", to_string(g.nodeCount()) + " areas, " + to_string(g.roadCount()) + " roads");
    json data;
    data["areas"] = areas;
    data["roads"] = roads;
    sendOk(res, data, trace);
}

void ApiServer::getSearch(const Request& req, Response& res) {
    string q = paramOrEmpty(req, "q");
    DSTrace trace;
    TrieMatch results[5];
    int found = sys.map().search(q, results, 5, &trace);
    json list = json::array();
    for (int i = 0; i < found; i++) {
        json item;
        item["id"] = results[i].value;
        item["name"] = results[i].word;
        list.push_back(item);
    }
    json data;
    data["query"] = q;
    data["suggestions"] = list;
    reply(res, data, trace, "search");
}

void ApiServer::getDryRun(const Request& req, Response& res) {
    int from = 0;
    int to = 0;
    if (!readIntParam(req, "from", from, res)) return;
    if (!readIntParam(req, "to", to, res)) return;
    const CityMap& cityMap = sys.map();
    if (!checkArea(cityMap, from, "from", res)) return;
    if (!checkArea(cityMap, to, "to", res)) return;

    DijkstraTrace t;
    Dijkstra::traceSteps(cityMap.graph(), from, to, t);
    json steps = json::array();
    for (int i = 0; i < t.stepCount; i++) {
        const DijkstraStep& s = t.steps[i];
        json heap = json::array();
        for (int k = 0; k < s.heapCount; k++) {
            json item;
            item["node"] = s.heap[k].value;
            item["name"] = cityMap.areaName(s.heap[k].value);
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
        for (int k = 0; k < cityMap.areaCount(); k++) distances.push_back(s.dist[k]);
        json step;
        step["popped"] = s.popped;
        step["poppedName"] = cityMap.areaName(s.popped);
        step["dist"] = s.poppedDist;
        step["stale"] = s.stale;
        step["heap"] = heap;
        step["distances"] = distances;
        step["relaxed"] = relaxed;
        step["explanation"] = s.explanation;
        steps.push_back(step);
    }
    DSTrace trace;
    trace.add("Dijkstra", "traceSteps", "O((V+E) log V)", to_string(t.stepCount) + " heap pops recorded");
    json data;
    data["from"] = from;
    data["to"] = to;
    data["steps"] = steps;
    data["found"] = t.result.found;
    data["distanceKm"] = t.result.distance;
    data["path"] = pathJson(t.result);
    data["pathNames"] = pathNamesJson(cityMap, t.result);
    data["roads"] = roadsJson(t.result);
    sys.log().addAll(trace, "lab");
    sendOk(res, data, trace);
}

