#include "core/RideSystem.h"

#include "core/BFS.h"
#include "core/Storage.h"

using namespace std;

static string roadLabel(const CityMap& cityMap, const Road& r) {
    return cityMap.areaName(r.from) + " - " + cityMap.areaName(r.to);
}

OpResult RideSystem::setTraffic(int from, int to, double factor, DSTrace& trace) {
    Graph& g = cityMap.graph();
    if (!g.isValidNode(from) || !g.isValidNode(to)) return errorResult(400, "INVALID_AREA", "Unknown area id");
    if (!(factor >= 1.0 && factor <= 3.0)) return errorResult(400, "INVALID_TRAFFIC", "Traffic factor must be between 1 and 3");
    int road = g.findRoad(from, to);
    trace.add("Graph", "findRoad", "O(deg)", cityMap.areaName(from) + " - " + cityMap.areaName(to) + (road == -1 ? ": no road" : ": found"));
    if (road == -1) return errorResult(404, "ROAD_NOT_FOUND", "No road between these areas");
    if (g.getRoad(road).trafficFactor == factor) return okResult(road, "Traffic is already x" + DSTrace::num(factor, 0));
    return applyRoadChange(road, factor, g.getRoad(road).blocked, true, trace);
}

OpResult RideSystem::setBlocked(int from, int to, bool blocked, DSTrace& trace) {
    Graph& g = cityMap.graph();
    if (!g.isValidNode(from) || !g.isValidNode(to)) return errorResult(400, "INVALID_AREA", "Unknown area id");
    int road = g.findRoad(from, to);
    trace.add("Graph", "findRoad", "O(deg)", cityMap.areaName(from) + " - " + cityMap.areaName(to) + (road == -1 ? ": no road" : ": found"));
    if (road == -1) return errorResult(404, "ROAD_NOT_FOUND", "No road between these areas");
    if (g.getRoad(road).blocked == blocked) return okResult(road, blocked ? "Road already blocked" : "Road already open");
    return applyRoadChange(road, g.getRoad(road).trafficFactor, blocked, true, trace);
}

// remember = true pushes the old state on the undo stack
OpResult RideSystem::applyRoadChange(int roadId, double factor, bool blocked, bool remember, DSTrace& trace) {
    Graph& g = cityMap.graph();
    const Road& road = g.getRoad(roadId);
    if (remember) {
        RoadChange change;
        change.roadId = roadId;
        change.oldTraffic = road.trafficFactor;
        change.oldBlocked = road.blocked;
        change.newTraffic = factor;
        change.newBlocked = blocked;
        roadUndo.push(change);
        trace.add("Stack", "push", "O(1)", "Saved old state of " + roadLabel(cityMap, road) + " for undo");
    }
    g.setTraffic(road.from, road.to, factor);
    g.setBlocked(road.from, road.to, blocked);
    string state = blocked ? "blocked" : "open, traffic x" + DSTrace::num(factor, 0);
    trace.add("Graph", blocked ? "blockEdge" : "setTraffic", "O(deg)", roadLabel(cityMap, road) + " is now " + state);
    onRoadChanged(roadId, trace);
    saveRoads();
    recordActivity(string(remember ? "Road " : "Undo: road ") + roadLabel(cityMap, road) + " is now " + state);
    return okResult(roadId, roadLabel(cityMap, road) + " is now " + state);
}

OpResult RideSystem::undoRoadChange(DSTrace& trace) {
    RoadChange change;
    if (!roadUndo.pop(change)) return errorResult(409, "NOTHING_TO_UNDO", "There is no road change to undo");
    trace.add("Stack", "pop", "O(1)", "Undo change on " + roadLabel(cityMap, cityMap.graph().getRoad(change.roadId)));
    OpResult r = applyRoadChange(change.roadId, change.oldTraffic, change.oldBlocked, false, trace);
    r.message = "Undone: " + r.message;
    return r;
}

bool RideSystem::tripUsesRoad(const Ride& r, int roadId) const {
    for (int i = 0; i + 1 < r.tripCount; i++) {
        if (cityMap.graph().findRoad(r.tripNodes[i], r.tripNodes[i + 1]) == roadId) return true;
    }
    return false;
}

void RideSystem::onRoadChanged(int roadId, DSTrace& trace) {
    // copy ids first because cancelling a ride removes it from the active list
    int count = active.size();
    int* ids = new int[count + 1];
    int k = 0;
    for (ListNode* p = active.getHead(); p != NULL; p = p->next) {
        ids[k] = p->value;
        k++;
    }
    for (int j = 0; j < count; j++) {
        Ride* r = findRide(ids[j]);
        if (r == NULL || isFinished(r->status)) continue;
        // planned trip of rides that have not started yet
        if (r->status != RideStatus::ON_TRIP && tripUsesRoad(*r, roadId)) {
            PathResult trip = Dijkstra::shortestPath(cityMap.graph(), r->pickup, r->drop, &trace);
            if (!trip.found) {
                cancelWithReason(*r, "Destination unreachable due to road block", Role::NONE, trace);
                continue;
            }
            setTrip(*r, trip);
        }
        Driver* d = users.findDriver(r->driverId);
        if (d == NULL || !d->motion.active() || clock >= d->motion.endTime()) continue;
        bool usesRoad = false;
        for (int leg = d->motion.legAt(clock) + 1; leg < d->motion.legCount; leg++) {
            if (d->motion.roads[leg] == roadId) usesRoad = true;
        }
        if (usesRoad) reroute(*r, *d, trace);
    }
    delete[] ids;
}

// the car finishes the road it is on, then follows a new Dijkstra route
void RideSystem::reroute(Ride& r, Driver& d, DSTrace& trace) {
    int i = d.motion.legAt(clock);
    int startNode = d.motion.nodes[i + 1];
    double startTime = d.motion.legEnd[i];
    bool toPickup = r.status == RideStatus::DRIVER_ARRIVING;
    int target = toPickup ? r.pickup : r.drop;

    if (!BFS::isReachable(cityMap.graph(), startNode, target, &trace)) {
        if (!toPickup) {
            cancelWithReason(r, "Destination unreachable due to road block", Role::NONE, trace);
            return;
        }
        // this driver is cut off from the pickup: free him and search again for the rider
        users.notify(d, "Ride #" + to_string(r.id) + " was cancelled for you, the road to the pickup is blocked");
        releaseDriver(d, trace);
        r.status = RideStatus::SEARCHING;
        r.driverId = -1;
        r.fare = r.offerFare;
        r.skipped.pushFront(d.id);
        r.nearbyCount = 0;
        r.bidCount = 0;
        r.demoPickScheduled = false;
        r.expiresAt = clock + config.requestTimeoutSeconds;
        startSearch(r, trace);
        return;
    }

    PathResult rest = Dijkstra::shortestPath(cityMap.graph(), startNode, target, &trace);
    Motion m;
    m.nodes[0] = d.motion.nodes[i];
    m.nodes[1] = startNode;
    m.roads[0] = d.motion.roads[i];
    m.legStart[0] = d.motion.legStart[i];
    m.legEnd[0] = startTime;
    m.legCount = 1;
    double t = startTime;
    for (int k = 0; k + 1 < rest.nodeCount && m.legCount + 1 < MAX_ROUTE; k++) {
        m.nodes[m.legCount + 1] = rest.nodes[k + 1];
        m.roads[m.legCount] = rest.roads[k];
        m.legStart[m.legCount] = t;
        t += legSeconds(rest.roads[k]);
        m.legEnd[m.legCount] = t;
        m.legCount++;
    }
    d.motion = m;
    r.eventVersion++;
    if (toPickup) {
        schedule(EventType::REACHED_PICKUP, r, t, 0, r.eventVersion, trace);
    } else {
        // the trip shown to the rider is the part already driven plus the new route
        for (int k = 0; k <= m.legCount; k++) r.tripNodes[k] = m.nodes[k];
        r.tripCount = m.legCount + 1;
        schedule(EventType::REACHED_DROP, r, t, 0, r.eventVersion, trace);
    }
    trace.add("Dijkstra", "reroute", "O((V+E) log V)",
              "Ride #" + to_string(r.id) + " re-routed from " + cityMap.areaName(startNode) + ", arrives in " +
                  DSTrace::num(t - clock, 0) + " s");
    saveRides();
}

// only roads that are not normal are saved
void RideSystem::saveRoads() {
    json list = json::array();
    const Graph& g = cityMap.graph();
    for (int i = 0; i < g.roadCount(); i++) {
        const Road& r = g.getRoad(i);
        if (!r.blocked && r.trafficFactor == 1.0) continue;
        json row;
        row["id"] = r.id;
        row["from"] = r.from;
        row["to"] = r.to;
        row["traffic"] = r.trafficFactor;
        row["blocked"] = r.blocked;
        list.push_back(row);
    }
    Storage::writeJson(dataFolder + "roads.json", list);
}

void RideSystem::loadRoads(string& log) {
    string warning;
    json list = Storage::readArray(dataFolder + "roads.json", warning);
    if (!warning.empty()) log += warning + "\n";
    Graph& g = cityMap.graph();
    for (int i = 0; i < (int)list.size(); i++) {
        json row = list[i];
        bool ok = row.is_object() && row.contains("from") && row["from"].is_number_integer() && row.contains("to") &&
                  row["to"].is_number_integer() && row.contains("traffic") && row["traffic"].is_number() &&
                  row.contains("blocked") && row["blocked"].is_boolean();
        int road = ok ? g.findRoad(row["from"].get<int>(), row["to"].get<int>()) : -1;
        double factor = ok ? row["traffic"].get<double>() : 0;
        if (!ok || road == -1 || factor < 1.0 || factor > 3.0) {
            log += "roads.json: skipped record " + to_string(i) + " (missing fields or unknown road)\n";
            continue;
        }
        const Road& r = g.getRoad(road);
        g.setTraffic(r.from, r.to, factor);
        g.setBlocked(r.from, r.to, row["blocked"].get<bool>());
    }
}

const Stack& RideSystem::undoStack() const {
    return roadUndo;
}
