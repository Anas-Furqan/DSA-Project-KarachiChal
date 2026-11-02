#include "api/JsonUtil.h"

#include <cmath>
#include <cstdlib>

#include "api/Server.h"
#include "api/Views.h"

using namespace std;

const int MAX_LIST = 200;

string lowerCase(string text) {
    string out = "";
    for (int i = 0; i < (int)text.size(); i++) {
        char c = text[i];
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
        out += c;
    }
    return out;
}

bool readRatingParam(const Request& req, string key, double& out, Response& res) {
    string text = paramOrEmpty(req, key);
    if (text.empty()) return true;
    char* end = NULL;
    out = strtod(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0' || out < 0 || out > 5) {
        sendError(res, 400, "INVALID_FIELD", "Query parameter '" + key + "' must be a rating between 0 and 5");
        return false;
    }
    return true;
}

void ApiServer::getPendingDrivers(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json list = json::array();
    for (QueueNode* q = sys.accounts().pendingDrivers().getFront(); q != NULL; q = q->next) {
        Driver* d = sys.accounts().findDriver(q->value);
        if (d != NULL) list.push_back(driverProfileJson(*d, sys));
    }
    DSTrace trace;
    trace.add("LinkedQueue", "traverse", "O(n)", to_string(list.size()) + " drivers waiting for approval, oldest first");
    json data;
    data["drivers"] = list;
    reply(res, data, trace, "admin");
}

void ApiServer::postApproveDriver(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int driverId = 0;
    if (!parseBody(req, res, body) || !readInt(body, "driverId", driverId, res)) return;
    DSTrace trace;
    replyResult(res, sys.approveDriver(driverId, trace), trace, "admin");
}

void ApiServer::postRejectDriver(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int driverId = 0;
    if (!parseBody(req, res, body) || !readInt(body, "driverId", driverId, res)) return;
    DSTrace trace;
    replyResult(res, sys.rejectDriver(driverId, trace), trace, "admin");
}

// with minRating / maxRating the AVL range query does the filtering, otherwise every driver is listed
void ApiServer::getAdminDrivers(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    double minRating = -1;
    double maxRating = -1;
    if (!readRatingParam(req, "minRating", minRating, res) || !readRatingParam(req, "maxRating", maxRating, res)) return;
    string search = lowerCase(paramOrEmpty(req, "q"));
    const Accounts& accounts = sys.accounts();
    DSTrace trace;
    json list = json::array();
    if (minRating >= 0 || maxRating >= 0) {
        if (minRating < 0) minRating = 0;
        if (maxRating < 0) maxRating = 5;
        int ratings[MAX_LIST];
        int ids[MAX_LIST];
        int found = accounts.leaderboard().rangeQuery((int)round(minRating * 100), (int)round(maxRating * 100), ratings, ids, MAX_LIST);
        trace.add("AVLTree", "rangeQuery", "O(log n + k)",
                  to_string(found) + " drivers rated " + DSTrace::num(minRating, 1) + " to " + DSTrace::num(maxRating, 1));
        for (int i = 0; i < found; i++) {
            Driver* d = accounts.findDriver(ids[i]);
            if (d == NULL) continue;
            string text = lowerCase(d->name + " " + d->phone + " " + d->plate);
            if (search.empty() || text.find(search) != string::npos) list.push_back(driverProfileJson(*d, sys));
        }
    } else {
        for (int i = 0; i < accounts.driverCount() && (int)list.size() < MAX_LIST; i++) {
            Driver* d = accounts.driverAt(i);
            string text = lowerCase(d->name + " " + d->phone + " " + d->plate);
            if (search.empty() || text.find(search) != string::npos) list.push_back(driverProfileJson(*d, sys));
        }
        trace.add("HashTable", "scan", "O(n)", to_string(list.size()) + " drivers listed");
    }
    json data;
    data["drivers"] = list;
    reply(res, data, trace, "admin");
}

void ApiServer::getAdminRides(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    string statusText = paramOrEmpty(req, "status");
    RideStatus wanted = RideStatus::SEARCHING;
    bool filter = !statusText.empty();
    if (filter && !parseRideStatus(statusText, wanted)) {
        sendError(res, 400, "INVALID_FIELD", "Unknown ride status");
        return;
    }
    json list = json::array();
    for (int i = sys.rideCount() - 1; i >= 0 && (int)list.size() < MAX_LIST; i--) {
        Ride* r = sys.rideAt(i);
        if (!filter || r->status == wanted) list.push_back(rideJson(*r, sys));
    }
    json data;
    data["rides"] = list;
    data["total"] = sys.rideCount();
    DSTrace trace;
    sendOk(res, data, trace);
}

void ApiServer::postAdminRoad(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int from = 0;
    int to = 0;
    string action;
    if (!parseBody(req, res, body)) return;
    if (!readInt(body, "from", from, res) || !readInt(body, "to", to, res) || !readString(body, "action", action, res)) return;
    DSTrace trace;
    if (action == "traffic") {
        if (!body.contains("factor") || !body["factor"].is_number()) {
            sendError(res, 400, "INVALID_TRAFFIC", "Field 'factor' must be a number between 1 and 3");
            return;
        }
        replyResult(res, sys.setTraffic(from, to, body["factor"].get<double>(), trace), trace, "admin");
    } else if (action == "block" || action == "unblock") {
        replyResult(res, sys.setBlocked(from, to, action == "block", trace), trace, "admin");
    } else {
        sendError(res, 400, "INVALID_ACTION", "Action must be traffic, block or unblock");
    }
}

void ApiServer::postAdminUndo(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    DSTrace trace;
    replyResult(res, sys.undoRoadChange(trace), trace, "admin");
}

void ApiServer::getAdminAnalytics(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    int completed = 0;
    int cancelled = 0;
    int waitCount = 0;
    double waitSum = 0;
    double revenue = 0;
    int byType[RIDE_TYPE_COUNT] = {0, 0, 0};
    int perHour[24];
    int pickups[MAX_NODES];
    for (int h = 0; h < 24; h++) perHour[h] = 0;
    for (int a = 0; a < MAX_NODES; a++) pickups[a] = 0;
    for (int i = 0; i < sys.rideCount(); i++) {
        Ride* r = sys.rideAt(i);
        byType[(int)r->type]++;
        pickups[r->pickup]++;
        perHour[(int)(((r->createdAt + 5 * 3600) / 3600) % 24)]++;
        if (r->status == RideStatus::COMPLETED) {
            completed++;
            revenue += r->fare;
        }
        if (r->status == RideStatus::CANCELLED) cancelled++;
        if (r->waitSeconds >= 0) {
            waitSum += r->waitSeconds;
            waitCount++;
        }
    }
    // top 5 pickup areas: pick the biggest remaining count five times
    json busiest = json::array();
    bool used[MAX_NODES];
    for (int a = 0; a < MAX_NODES; a++) used[a] = false;
    for (int k = 0; k < 5; k++) {
        int best = -1;
        for (int a = 0; a < sys.map().areaCount(); a++) {
            if (!used[a] && pickups[a] > 0 && (best == -1 || pickups[a] > pickups[best])) best = a;
        }
        if (best == -1) break;
        used[best] = true;
        json row;
        row["area"] = best;
        row["name"] = sys.map().areaName(best);
        row["requests"] = pickups[best];
        busiest.push_back(row);
    }
    json hours = json::array();
    for (int h = 0; h < 24; h++) hours.push_back(perHour[h]);
    json types;
    for (int t = 0; t < RIDE_TYPE_COUNT; t++) types[rideTypeName((RideType)t)] = byType[t];
    json top = nullptr;
    const Accounts& accounts = sys.accounts();
    for (int i = 0; i < accounts.driverCount(); i++) {
        Driver* d = accounts.driverAt(i);
        if (d->earnings > 0 && (top.is_null() || d->earnings > top["earnings"].get<double>())) top = driverProfileJson(*d, sys);
    }
    json data;
    data["totalRides"] = sys.rideCount();
    data["completed"] = completed;
    data["cancelled"] = cancelled;
    data["active"] = sys.activeRides().size();
    data["searching"] = sys.searchingQueue().size();
    data["avgWaitMin"] = waitCount > 0 ? waitSum / waitCount / 60.0 : 0;
    data["avgFare"] = completed > 0 ? revenue / completed : 0;
    data["revenue"] = revenue;
    data["busiest"] = busiest;
    data["ridesPerHour"] = hours;
    data["byType"] = types;
    data["topEarner"] = top;
    data["riders"] = accounts.riderCount();
    data["drivers"] = accounts.driverCount();
    DSTrace trace;
    trace.add("HashTable", "scan", "O(n)", "Scanned " + to_string(sys.rideCount()) + " rides");
    reply(res, data, trace, "admin");
}

// online drivers with their routes, active rides, changed roads and counts for the dashboard map
void ApiServer::getAdminLive(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    const Accounts& accounts = sys.accounts();
    json drivers = json::array();
    int online = 0;
    for (int i = 0; i < accounts.driverCount(); i++) {
        Driver* d = accounts.driverAt(i);
        if (d->status == DriverStatus::PENDING || d->status == DriverStatus::REJECTED || d->status == DriverStatus::OFFLINE) continue;
        drivers.push_back(driverLiveJson(*d, sys));
        if (d->status == DriverStatus::AVAILABLE) online++;
    }
    json rides = json::array();
    for (ListNode* p = sys.activeRides().getHead(); p != NULL; p = p->next) {
        Ride* r = sys.findRide(p->value);
        if (r != NULL) rides.push_back(rideJson(*r, sys));
    }
    json roads = json::array();
    const Graph& g = sys.map().graph();
    for (int i = 0; i < g.roadCount(); i++) {
        const Road& r = g.getRoad(i);
        if (!r.blocked && r.trafficFactor == 1.0) continue;
        json road;
        road["id"] = r.id;
        road["traffic"] = r.trafficFactor;
        road["blocked"] = r.blocked;
        roads.push_back(road);
    }
    json surge = json::array();
    for (int a = 0; a < sys.map().areaCount(); a++) {
        SurgeInfo s = sys.surge().infoAt(a);
        if (s.multiplier <= 1.0) continue;
        json zone;
        zone["area"] = a;
        zone["multiplier"] = s.multiplier;
        zone["demand"] = s.demand;
        zone["supply"] = s.supply;
        surge.push_back(zone);
    }
    json counts;
    counts["pendingApprovals"] = accounts.pendingDrivers().size();
    counts["onlineDrivers"] = drivers.size();
    counts["freeDrivers"] = online;
    counts["activeRides"] = sys.activeRides().size();
    counts["searching"] = sys.searchingQueue().size();
    counts["riders"] = accounts.riderCount();
    counts["drivers"] = accounts.driverCount();
    counts["undo"] = sys.undoStack().size();
    json data;
    data["now"] = sys.now();
    data["demoSpeed"] = sys.getDemoSpeed();
    data["drivers"] = drivers;
    data["rides"] = rides;
    data["roads"] = roads;
    data["surge"] = surge;
    data["counts"] = counts;
    DSTrace trace;
    sendOk(res, data, trace);
}

void ApiServer::getLeaderboard(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    int ratings[10];
    int ids[10];
    int found = sys.accounts().leaderboard().topN(ratings, ids, 10);
    json list = json::array();
    for (int i = 0; i < found; i++) {
        Driver* d = sys.accounts().findDriver(ids[i]);
        if (d == NULL) continue;
        json row = driverProfileJson(*d, sys);
        row["rank"] = (int)list.size() + 1;
        list.push_back(row);
    }
    DSTrace trace;
    trace.add("AVLTree", "inOrder(topN)", "O(log n + N)",
              "Top " + to_string(list.size()) + " of " + to_string(sys.accounts().leaderboard().size()) + " rated drivers");
    json data;
    data["top"] = list;
    reply(res, data, trace, "admin");
}

void ApiServer::postDemoDrivers(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int count = 0;
    if (!parseBody(req, res, body) || !readInt(body, "count", count, res)) return;
    DSTrace trace;
    replyResult(res, sys.addDemoDrivers(count, trace), trace, "admin");
}

void ApiServer::postDemoRides(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int count = 0;
    if (!parseBody(req, res, body) || !readInt(body, "count", count, res)) return;
    DSTrace trace;
    replyResult(res, sys.addDemoRides(count, trace), trace, "admin");
}

void ApiServer::postDemoSpeed(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int speed = 0;
    if (!parseBody(req, res, body) || !readInt(body, "value", speed, res)) return;
    if (!sys.setDemoSpeed(speed)) {
        sendError(res, 400, "INVALID_SPEED", "Demo speed must be between 1 and 60");
        return;
    }
    DSTrace trace;
    replyResult(res, okResult(speed, "Cars now drive " + to_string(speed) + "x faster than real time"), trace, "admin");
}

json settingsJson(const Settings& s) {
    json fares;
    for (int t = 0; t < RIDE_TYPE_COUNT; t++) {
        json f;
        f["base"] = s.baseFare[t];
        f["perKm"] = s.perKmFare[t];
        fares[rideTypeName((RideType)t)] = f;
    }
    json j;
    j["minFarePercent"] = s.minFarePercent;
    j["searchRadiusKm"] = s.searchRadiusKm;
    j["requestTimeoutSeconds"] = s.requestTimeoutSeconds;
    j["bidTimeoutSeconds"] = s.bidTimeoutSeconds;
    j["maxFareMultiplier"] = s.maxFareMultiplier;
    j["demoSpeed"] = s.demoSpeed;
    j["fares"] = fares;
    return j;
}

void ApiServer::getSettings(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    DSTrace trace;
    sendOk(res, settingsJson(sys.settings()), trace);
}

// every field is optional; the whole set is validated in RideSystem::setSettings
void ApiServer::postSettings(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    if (!parseBody(req, res, body)) return;
    Settings s = sys.settings();
    string intKeys[3] = {"minFarePercent", "requestTimeoutSeconds", "bidTimeoutSeconds"};
    int* intValues[3] = {&s.minFarePercent, &s.requestTimeoutSeconds, &s.bidTimeoutSeconds};
    for (int i = 0; i < 3; i++) {
        if (!body.contains(intKeys[i])) continue;
        if (!readInt(body, intKeys[i], *intValues[i], res)) return;
    }
    if (body.contains("demoSpeed") && !readInt(body, "demoSpeed", s.demoSpeed, res)) return;
    string numberKeys[2] = {"searchRadiusKm", "maxFareMultiplier"};
    double* numberValues[2] = {&s.searchRadiusKm, &s.maxFareMultiplier};
    for (int i = 0; i < 2; i++) {
        if (!body.contains(numberKeys[i])) continue;
        if (!body[numberKeys[i]].is_number()) {
            sendError(res, 400, "INVALID_FIELD", "Field '" + numberKeys[i] + "' must be a number");
            return;
        }
        *numberValues[i] = body[numberKeys[i]].get<double>();
    }
    if (body.contains("fares") && body["fares"].is_object()) {
        for (int t = 0; t < RIDE_TYPE_COUNT; t++) {
            string name = rideTypeName((RideType)t);
            if (!body["fares"].contains(name) || !body["fares"][name].is_object()) continue;
            json f = body["fares"][name];
            if (f.contains("base") && !readInt(f, "base", s.baseFare[t], res)) return;
            if (f.contains("perKm") && !readInt(f, "perKm", s.perKmFare[t], res)) return;
        }
    }
    DSTrace trace;
    OpResult r = sys.setSettings(s);
    if (!r.ok) {
        sendFailure(res, r);
        return;
    }
    sys.touch();
    reply(res, settingsJson(sys.settings()), trace, "admin");
}

void ApiServer::postResetRides(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    DSTrace trace;
    replyResult(res, sys.resetRides(trace), trace, "admin");
}
