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

// profile, the current offer or trip, and the latest notifications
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
    data["offer"] = nullptr;
    data["trip"] = nullptr;
    Ride* r = sys.findRide(d->rideId);
    if (r != NULL && d->status == DriverStatus::OFFERED) {
        data["offer"] = rideJson(*r, sys);
    } else if (r != NULL) {
        data["trip"] = rideJson(*r, sys);
    }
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

void ApiServer::postDriverAccept(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    DSTrace trace;
    replyResult(res, sys.acceptOffer(driverId, trace), trace, "driver");
}

void ApiServer::postDriverReject(const Request& req, Response& res) {
    int driverId = 0;
    if (!authorize(req, res, Role::DRIVER, driverId)) return;
    DSTrace trace;
    replyResult(res, sys.rejectOffer(driverId, trace), trace, "driver");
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
