#include "api/JsonUtil.h"

#include "api/Server.h"
#include "api/Views.h"

using namespace std;

// route, distance, ETA and fare for every ride type, shown before booking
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
    for (int t = 0; t < RIDE_TYPE_COUNT; t++) fares[rideTypeName((RideType)t)] = computeFare(sys.settings(), (RideType)t, p.distance, surge);
    json data;
    data["nodes"] = pathJson(p);
    data["names"] = pathNamesJson(cityMap, p);
    data["distanceKm"] = p.distance;
    data["etaMin"] = p.distance / CAR_SPEED_KMH * 60.0;
    data["surge"] = surge;
    data["fares"] = fares;
    reply(res, data, trace, "rider");
}

void ApiServer::postRiderBook(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    json body;
    int pickup = 0;
    int drop = 0;
    string typeText;
    if (!parseBody(req, res, body)) return;
    if (!readInt(body, "pickupAreaId", pickup, res) || !readInt(body, "dropAreaId", drop, res) ||
        !readString(body, "rideType", typeText, res)) {
        return;
    }
    RideType type;
    if (!parseRideType(typeText, type)) {
        sendError(res, 400, "INVALID_RIDE_TYPE", "Ride type must be BIKE, MINI or AC");
        return;
    }
    DSTrace trace;
    OpResult r = sys.book(riderId, pickup, drop, type, trace);
    replyResult(res, r, trace, "rider");
}

void ApiServer::postRiderCancel(const Request& req, Response& res) {
    int riderId = 0;
    if (!authorize(req, res, Role::RIDER, riderId)) return;
    DSTrace trace;
    replyResult(res, sys.cancelRide(riderId, trace), trace, "rider");
}

// the active ride (with the driver's live position) or the last ride still waiting for a rating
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
    Ride* r = sys.findRide(rider->activeRideId);
    if (r != NULL) {
        data["ride"] = rideJson(*r, sys);
        Driver* d = sys.accounts().findDriver(r->driverId);
        if (d != NULL) data["driver"] = driverLiveJson(*d, sys);
        int position = 0;
        for (QueueNode* q = sys.waitingQueue().getFront(); q != NULL; q = q->next) {
            position++;
            if (q->value == r->id) data["queuePosition"] = position;
        }
    } else if (rider->history.getHead() != NULL) {
        Ride* last = sys.findRide(rider->history.getHead()->value);
        if (last != NULL && last->status == RideStatus::COMPLETED && last->rating == 0) data["toRate"] = rideJson(*last, sys);
        if (last != NULL && last->status == RideStatus::CANCELLED) data["lastCancelled"] = rideJson(*last, sys);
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
    replyResult(res, sys.rateRide(riderId, rideId, stars, trace), trace, "rider");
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
