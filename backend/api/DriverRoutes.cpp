#include "api/JsonUtil.h"

#include "api/Server.h"
#include "api/Views.h"

using namespace std;

void ApiServer::postDriverOnline(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    json body;
    int area = 0;
    if (!parseBody(req, res, body) || !readInt(body, "areaId", area, res)) return;
    DSTrace trace;
    replyResult(res, sys.goOnline(driverId, area, trace), trace, "driver");
}

void ApiServer::postDriverOffline(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    DSTrace trace;
    replyResult(res, sys.goOffline(driverId, trace), trace, "driver");
}

// profile, open requests near him (with his own bid), the current trip and notifications
void ApiServer::getDriverCurrent(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    Driver* d = sys.accounts().findDriver(driverId);
    if (d == NULL) {
        sendError(res, 404, "DRIVER_NOT_FOUND", "Driver account not found");
        return;
    }
    json data;
    data["now"] = sys.now();
    data["driver"] = driverProfileJson(*d, sys);
    data["live"] = driverLiveJson(*d, sys);
    data["trip"] = nullptr;
    Ride* trip = sys.findRide(d->rideId);
    if (trip != NULL && trip->driverId == d->id && !isFinished(trip->status)) {
        data["trip"] = rideJson(*trip, sys);
    } else if (d->history.getHead() != NULL) {
        Ride* last = sys.findRide(d->history.getHead()->value);
        if (last != NULL && last->status == RideStatus::COMPLETED && last->riderRating == 0) data["toRate"] = rideJson(*last, sys);
    }
    int ids[MAX_NEARBY * 4];
    int count = sys.requestsFor(*d, ids, MAX_NEARBY * 4);
    json requests = json::array();
    for (int i = 0; i < count; i++) {
        Ride* r = sys.findRide(ids[i]);
        if (r == NULL) continue;
        json item = rideJson(*r, sys);
        item["pickupKm"] = sys.pickupKmFor(*r, d->id);
        const Bid* b = sys.findBid(*r, d->id);
        item["myBid"] = b != NULL && sys.bidIsValid(*r, *b) ? b->price : 0;
        requests.push_back(item);
    }
    data["requests"] = requests;
    json notes = json::array();
    int shown = 0;
    for (ListNode* p = d->notifications.getHead(); p != NULL && shown < 10; p = p->next) {
        json note;
        note["id"] = p->value;
        note["text"] = sys.accounts().noteText(p->value);
        note["time"] = sys.accounts().noteTime(p->value);
        notes.push_back(note);
        shown++;
    }
    data["notifications"] = notes;
    DSTrace trace;
    sendOk(res, data, trace);
}

void ApiServer::postDriverBid(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    json body;
    int rideId = 0;
    int price = 0;
    if (!parseBody(req, res, body)) return;
    if (!readInt(body, "rideId", rideId, res) || !readInt(body, "price", price, res)) return;
    DSTrace trace;
    replyResult(res, sys.placeBid(driverId, rideId, price, trace), trace, "driver");
}

void ApiServer::postDriverSkip(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    json body;
    int rideId = 0;
    if (!parseBody(req, res, body) || !readInt(body, "rideId", rideId, res)) return;
    DSTrace trace;
    replyResult(res, sys.skipRequest(driverId, rideId, trace), trace, "driver");
}

void ApiServer::postDriverCancel(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    json body;
    string reason;
    if (!parseBody(req, res, body) || !readString(body, "reason", reason, res)) return;
    DSTrace trace;
    replyResult(res, sys.cancelByDriver(driverId, reason, trace), trace, "driver");
}

void ApiServer::postDriverArrived(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    DSTrace trace;
    replyResult(res, sys.driverArrived(driverId, trace), trace, "driver");
}

void ApiServer::postDriverStart(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    DSTrace trace;
    replyResult(res, sys.startTrip(driverId, trace), trace, "driver");
}

void ApiServer::postDriverComplete(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    DSTrace trace;
    replyResult(res, sys.completeTrip(driverId, trace), trace, "driver");
}

void ApiServer::postDriverRateRider(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    json body;
    int rideId = 0;
    int stars = 0;
    if (!parseBody(req, res, body)) return;
    if (!readInt(body, "rideId", rideId, res) || !readInt(body, "rating", stars, res)) return;
    DSTrace trace;
    replyResult(res, sys.rateRider(driverId, rideId, stars, trace), trace, "driver");
}

void ApiServer::getDriverHistory(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    Driver* d = sys.accounts().findDriver(driverId);
    if (d == NULL) {
        sendError(res, 404, "DRIVER_NOT_FOUND", "Driver account not found");
        return;
    }
    DSTrace trace;
    trace.add("LinkedList", "traverse", "O(n)", to_string(d->history.size()) + " rides, newest first");
    json data;
    data["rides"] = historyJson(d->history, sys);
    reply(res, data, trace, "driver");
}
