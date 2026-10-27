#include "api/JsonUtil.h"

#include "api/Server.h"

using namespace std;

const int MAX_TRIE_VIEW = 60;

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
    sendOk(res, data, trace);
}

// route, distance, ETA and fare for every ride type, shown before booking
void ApiServer::getQuote(const Request& req, Response& res) {
    int from = 0;
    int to = 0;
    if (!readIntParam(req, "from", from, res)) return;
    if (!readIntParam(req, "to", to, res)) return;
    const CityMap& cityMap = sys.map();
    if (!checkArea(cityMap, from, "from", res)) return;
    if (!checkArea(cityMap, to, "to", res)) return;
    if (from == to) {
        sendError(res, 400, "SAME_LOCATION", "Pickup and drop must be different areas");
        return;
    }
    DSTrace trace;
    PathResult p = Dijkstra::shortestPath(cityMap.graph(), from, to, &trace);
    if (!p.found) {
        sendError(res, 409, "UNREACHABLE", "Destination unreachable due to road block");
        return;
    }
    double surge = sys.surge().multiplierAt(from);
    json fares;
    for (int t = 0; t < RIDE_TYPE_COUNT; t++) fares[rideTypeName((RideType)t)] = computeFare((RideType)t, p.distance, surge);
    json data;
    data["nodes"] = pathJson(p);
    data["names"] = pathNamesJson(cityMap, p);
    data["roads"] = roadsJson(p);
    data["distanceKm"] = p.distance;
    data["etaMin"] = p.distance / CAR_SPEED_KMH * 60.0;
    data["surge"] = surge;
    data["fares"] = fares;
    sendOk(res, data, trace);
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
    sendOk(res, data, trace);
}

void ApiServer::getSnapshot(const Request& req, Response& res) {
    const CityMap& cityMap = sys.map();

    json heapItems = json::array();
    for (int i = 0; i < sys.events().size(); i++) {
        HeapItem e = sys.events().itemAt(i);
        json item;
        item["time"] = e.key;
        item["type"] = eventTypeName((EventType)e.type);
        item["rideId"] = e.value;
        heapItems.push_back(item);
    }
    json heap;
    heap["size"] = sys.events().size();
    heap["items"] = heapItems;

    string prefix = CityMap::normalize(paramOrEmpty(req, "prefix"));
    if (prefix.size() > 40) prefix = prefix.substr(0, 40);
    TrieViewNode trieView[MAX_TRIE_VIEW];
    int trieCount = cityMap.trie().branchView(prefix, trieView, MAX_TRIE_VIEW);
    json trieNodes = json::array();
    for (int i = 0; i < trieCount; i++) {
        json n;
        n["ch"] = trieView[i].ch == '\0' ? string("") : string(1, trieView[i].ch);
        n["parent"] = trieView[i].parent;
        n["depth"] = trieView[i].depth;
        n["isEnd"] = trieView[i].isEnd;
        n["onPath"] = trieView[i].onPath;
        n["word"] = trieView[i].word;
        trieNodes.push_back(n);
    }
    json trie;
    trie["prefix"] = prefix;
    trie["matched"] = cityMap.trie().matchedLength(prefix);
    trie["nodes"] = trieNodes;
    trie["words"] = cityMap.trie().wordCount();
    trie["nodeCount"] = cityMap.trie().nodeCount();

    json data;
    data["time"] = sys.now();
    data["heap"] = heap;
    data["trie"] = trie;
    DSTrace trace;
    sendOk(res, data, trace);
}
