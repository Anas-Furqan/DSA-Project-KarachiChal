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
