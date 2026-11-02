#include "api/JsonUtil.h"

#include "api/Server.h"
#include "api/Views.h"

using namespace std;

// route, distance, ETA and the estimated fare per ride type, with the lowest and highest offer allowed
void ApiServer::getRiderQuote(const Request& req, Response& res) {
    int riderId = 0;
    int from = 0;
    int to = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    if (!readIntParam(req, "from", from, res) || !readIntParam(req, "to", to, res)) return;
    const CityMap& cityMap = sys.map();
    if (!checkArea(cityMap, from, "pickup", res) || !checkArea(cityMap, to, "drop", res)) return;
    if (from == to) {
        sendError(res, 400, "SAME_LOCATION", "Pickup and drop must be different areas");
        return;
    }
    DSTrace trace;
    PathResult p = Dijkstra::shortestPath(cityMap.graph(), from, to, &trace);
    if (!p.found) {
        sys.log().addAll(trace, "rider");
        sendError(res, 409, "UNREACHABLE", "Destination unreachable due to road block");
        return;
    }
    double surge = sys.surge().multiplierAt(from);
    trace.add("BFS+HashTable", "surge", "O(1)", cityMap.areaName(from) + " surge x" + DSTrace::num(surge, 2));
    json fares;
    for (int t = 0; t < RIDE_TYPE_COUNT; t++) {
        int estimate = computeFare(sys.settings(), (RideType)t, p.distance, surge);
        json f;
        f["estimate"] = estimate;
        f["min"] = minimumFare(sys.settings(), estimate);
        f["max"] = maximumFare(sys.settings(), estimate);
        fares[rideTypeName((RideType)t)] = f;
    }
    json data;
    data["nodes"] = pathJson(p);
    data["names"] = pathNamesJson(cityMap, p);
    data["distanceKm"] = p.distance;
    data["etaMin"] = p.distance / CAR_SPEED_KMH * 60.0;
    data["surge"] = surge;
    data["fares"] = fares;
    data["minFarePercent"] = sys.settings().minFarePercent;
    reply(res, data, trace, "rider");
}

void ApiServer::postRiderRequest(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    json body;
    int pickup = 0;
    int drop = 0;
    int fare = 0;
    string typeText;
    if (!parseBody(req, res, body)) return;
    if (!readInt(body, "pickupAreaId", pickup, res) || !readInt(body, "dropAreaId", drop, res) ||
        !readString(body, "rideType", typeText, res) || !readInt(body, "fare", fare, res)) {
        return;
    }
    RideType type;
    if (!parseRideType(typeText, type)) {
        sendError(res, 400, "INVALID_RIDE_TYPE", "Ride type must be BIKE, MINI or AC");
        return;
    }
    DSTrace trace;
    replyResult(res, sys.requestRide(riderId, pickup, drop, type, fare, trace), trace, "rider");
}

void ApiServer::postRiderRaise(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    json body;
    int fare = 0;
    if (!parseBody(req, res, body) || !readInt(body, "fare", fare, res)) return;
    DSTrace trace;
    replyResult(res, sys.raiseFare(riderId, fare, trace), trace, "rider");
}

void ApiServer::postRiderAcceptBid(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    json body;
    int driverId = 0;
    if (!parseBody(req, res, body) || !readInt(body, "driverId", driverId, res)) return;
    DSTrace trace;
    replyResult(res, sys.acceptBid(riderId, driverId, trace), trace, "rider");
}

void ApiServer::postRiderCancel(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    json body;
    string reason;
    if (!parseBody(req, res, body) || !readString(body, "reason", reason, res)) return;
    DSTrace trace;
    replyResult(res, sys.cancelByRider(riderId, reason, trace), trace, "rider");
}

// the active ride with live bids (cheapest first) and the driver's car, or the last ride to rate
void ApiServer::getRiderCurrent(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    Rider* rider = sys.accounts().findRider(riderId);
    if (rider == NULL) {
        sendError(res, 404, "RIDER_NOT_FOUND", "Rider account not found");
        return;
    }
    json data;
    data["now"] = sys.now();
    data["rider"] = riderJson(*rider);
    data["ride"] = nullptr;
    data["driver"] = nullptr;
    data["toRate"] = nullptr;
    data["lastClosed"] = nullptr;
    data["bids"] = json::array();
    Ride* r = sys.findRide(rider->activeRideId);
    if (r != NULL) {
        data["ride"] = rideJson(*r, sys);
        Driver* d = sys.accounts().findDriver(r->driverId);
        if (d != NULL) data["driver"] = driverLiveJson(*d, sys);
        Bid bids[MAX_NEARBY];
        int count = sys.sortedBids(*r, bids, MAX_NEARBY);
        json list = json::array();
        for (int i = 0; i < count; i++) list.push_back(bidJson(bids[i], sys));
        data["bids"] = list;
    } else if (rider->history.getHead() != NULL) {
        Ride* last = sys.findRide(rider->history.getHead()->value);
        if (last != NULL && last->status == RideStatus::COMPLETED && last->rating == 0) data["toRate"] = rideJson(*last, sys);
        if (last != NULL && last->status != RideStatus::COMPLETED) data["lastClosed"] = rideJson(*last, sys);
    }
    DSTrace trace;
    sendOk(res, data, trace);
}

void ApiServer::postRiderRate(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    json body;
    int rideId = 0;
    int stars = 0;
    if (!parseBody(req, res, body)) return;
    if (!readInt(body, "rideId", rideId, res) || !readInt(body, "rating", stars, res)) return;
    DSTrace trace;
    replyResult(res, sys.rateDriver(riderId, rideId, stars, trace), trace, "rider");
}

void ApiServer::getRiderHistory(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    Rider* rider = sys.accounts().findRider(riderId);
    if (rider == NULL) {
        sendError(res, 404, "RIDER_NOT_FOUND", "Rider account not found");
        return;
    }
    DSTrace trace;
    trace.add("LinkedList", "traverse", "O(n)", to_string(rider->history.size()) + " rides, newest first");
    json data;
    data["rides"] = historyJson(rider->history, sys);
    reply(res, data, trace, "rider");
}

// only approved, online drivers within the search radius are shown to riders
void ApiServer::getRiderNearby(const Request& req, Response& res) {
    int riderId = 0;
    int area = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    if (!readIntParam(req, "areaId", area, res) || !checkArea(sys.map(), area, "pickup", res)) return;
    double dist[MAX_NODES];
    int ids[MAX_NEARBY];
    double kms[MAX_NEARBY];
    int found = sys.findNearbyDrivers(area, RideType::MINI, true, dist, ids, kms, MAX_NEARBY, NULL);
    json list = json::array();
    for (int i = 0; i < found; i++) {
        Driver* d = sys.accounts().findDriver(ids[i]);
        if (d == NULL) continue;
        json item = driverLiveJson(*d, sys);
        item["km"] = kms[i];
        list.push_back(item);
    }
    json data;
    data["now"] = sys.now();
    data["drivers"] = list;
    DSTrace trace;
    sendOk(res, data, trace);
}
