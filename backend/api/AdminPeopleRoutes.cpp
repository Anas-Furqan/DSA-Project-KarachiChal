#include "api/JsonUtil.h"

#include <cmath>
#include <cstdlib>

#include "api/Server.h"
#include "api/Views.h"

using namespace std;

const int MAX_PAGE_SIZE = 50;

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

// page is 1-based; pageSize 1..50
bool readPaging(const Request& req, int& page, int& pageSize, Response& res) {
    page = 1;
    pageSize = 10;
    if (!paramOrEmpty(req, "page").empty() && !readIntParam(req, "page", page, res)) return false;
    if (!paramOrEmpty(req, "pageSize").empty() && !readIntParam(req, "pageSize", pageSize, res)) return false;
    if (page < 1 || pageSize < 1 || pageSize > MAX_PAGE_SIZE) {
        sendError(res, 400, "INVALID_FIELD", "page must be 1 or more and pageSize 1 to 50");
        return false;
    }
    return true;
}

json pageJson(const json& all, int page, int pageSize) {
    json items = json::array();
    int start = (page - 1) * pageSize;
    for (int i = start; i < (int)all.size() && i < start + pageSize; i++) items.push_back(all[i]);
    json data;
    data["items"] = items;
    data["total"] = all.size();
    data["page"] = page;
    data["pageSize"] = pageSize;
    data["pages"] = all.size() == 0 ? 1 : ((int)all.size() + pageSize - 1) / pageSize;
    return data;
}

// fields are read as strings / ints; Accounts checks every rule again
bool readDriverInfo(const json& body, DriverInfo& info, Response& res) {
    if (!readString(body, "name", info.name, res) || !readString(body, "phone", info.phone, res) ||
        !readString(body, "vehicleType", info.vehicleType, res) || !readString(body, "plate", info.plate, res) ||
        !readInt(body, "homeArea", info.homeArea, res)) {
        return false;
    }
    string optional[4] = {"password", "cnic", "vehicleModel", "vehicleColor"};
    string* values[4] = {&info.password, &info.cnic, &info.vehicleModel, &info.vehicleColor};
    for (int i = 0; i < 4; i++) {
        *values[i] = "";
        if (!body.contains(optional[i]) || body[optional[i]].is_null()) continue;
        if (!body[optional[i]].is_string()) {
            sendError(res, 400, "INVALID_FIELD", "Field '" + optional[i] + "' must be text");
            return false;
        }
        *values[i] = body[optional[i]].get<string>();
    }
    return true;
}

bool matchesSearch(string search, string text) {
    return search.empty() || lowerCase(text).find(search) != string::npos;
}

// with minRating / maxRating the AVL range query picks the drivers, otherwise every driver is checked
void ApiServer::getAdminDrivers(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    double minRating = -1;
    double maxRating = -1;
    int page = 1;
    int pageSize = 10;
    if (!readRatingParam(req, "minRating", minRating, res) || !readRatingParam(req, "maxRating", maxRating, res)) return;
    if (!readPaging(req, page, pageSize, res)) return;
    string search = lowerCase(paramOrEmpty(req, "q"));
    string status = paramOrEmpty(req, "status");
    string type = paramOrEmpty(req, "type");
    const Accounts& accounts = sys.accounts();
    DSTrace trace;
    json all = json::array();
    int* ids = new int[accounts.driverCount() + 1];
    int count = 0;
    if (minRating >= 0 || maxRating >= 0) {
        if (minRating < 0) minRating = 0;
        if (maxRating < 0) maxRating = 5;
        int* ratings = new int[accounts.driverCount() + 1];
        count = accounts.leaderboard().rangeQuery((int)round(minRating * 100), (int)round(maxRating * 100), ratings, ids,
                                                  accounts.driverCount() + 1);
        delete[] ratings;
        trace.add("AVLTree", "rangeQuery", "O(log n + k)",
                  to_string(count) + " drivers rated " + DSTrace::num(minRating, 1) + " to " + DSTrace::num(maxRating, 1));
    } else {
        for (int i = 0; i < accounts.driverCount(); i++) ids[i] = accounts.driverAt(i)->id;
        count = accounts.driverCount();
    }
    for (int i = 0; i < count; i++) {
        Driver* d = accounts.findDriver(ids[i]);
        if (d == NULL) continue;
        if (!status.empty() && driverStatusName(d->status) != status) {
            bool online = d->status == DriverStatus::AVAILABLE || d->status == DriverStatus::TO_PICKUP ||
                          d->status == DriverStatus::AT_PICKUP || d->status == DriverStatus::ON_TRIP;
            if (!(status == "ONLINE" && online)) continue;
        }
        if (!type.empty() && rideTypeName(d->type) != type) continue;
        if (!matchesSearch(search, d->name + " " + d->phone + " " + d->plate)) continue;
        all.push_back(driverProfileJson(*d, sys));
    }
    delete[] ids;
    reply(res, pageJson(all, page, pageSize), trace, "admin");
}

void ApiServer::getAdminDriver(const Request& req, Response& res) {
    int adminId = 0;
    int id = 0;
    if (!authorize(req, res, Role::ADMIN, adminId) || !readIntParam(req, "id", id, res)) return;
    Driver* d = sys.accounts().findDriver(id);
    if (d == NULL) {
        sendError(res, 404, "DRIVER_NOT_FOUND", "No driver with id " + to_string(id));
        return;
    }
    json data = driverProfileJson(*d, sys);
    data["rides"] = historyJson(d->history, sys);
    DSTrace trace;
    trace.add("HashTable", "find", "O(1) avg", "Driver #" + to_string(id) + " found by id");
    reply(res, data, trace, "admin");
}

void ApiServer::postCreateDriver(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    DriverInfo info;
    if (!parseBody(req, res, body) || !readDriverInfo(body, info, res)) return;
    DSTrace trace;
    OpResult r = sys.accounts().createDriver(info, sys.map().areaCount(), false, true);
    if (r.ok) {
        trace.add("HashTable", "insert", "O(1) avg", "Driver #" + to_string(r.id) + " added by phone, plate and id");
        sys.recordActivity("Admin created driver " + info.name);
    }
    replyResult(res, r, trace, "admin");
}

void ApiServer::postUpdateDriver(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int id = 0;
    DriverInfo info;
    if (!parseBody(req, res, body) || !readInt(body, "id", id, res) || !readDriverInfo(body, info, res)) return;
    DSTrace trace;
    trace.add("HashTable", "find", "O(1) avg", "Is the new phone or plate used by someone else?");
    replyResult(res, sys.accounts().updateDriver(id, info, sys.map().areaCount()), trace, "admin");
}

void ApiServer::postSuspendDriver(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int id = 0;
    if (!parseBody(req, res, body) || !readInt(body, "id", id, res)) return;
    if (!body.contains("suspended") || !body["suspended"].is_boolean()) {
        sendError(res, 400, "MISSING_FIELD", "Field 'suspended' must be true or false");
        return;
    }
    DSTrace trace;
    OpResult r = sys.accounts().setSuspended(id, body["suspended"].get<bool>());
    if (r.ok) sys.recordActivity(r.message);
    replyResult(res, r, trace, "admin");
}

void ApiServer::postDeleteDriver(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int id = 0;
    if (!parseBody(req, res, body) || !readInt(body, "id", id, res)) return;
    DSTrace trace;
    OpResult r = sys.accounts().deleteDriver(id, trace);
    if (r.ok) sys.recordActivity("Admin: " + r.message);
    replyResult(res, r, trace, "admin");
}

void ApiServer::getAdminRiders(const Request& req, Response& res) {
    int adminId = 0;
    int page = 1;
    int pageSize = 10;
    if (!authorize(req, res, Role::ADMIN, adminId) || !readPaging(req, page, pageSize, res)) return;
    string search = lowerCase(paramOrEmpty(req, "q"));
    string status = paramOrEmpty(req, "status");
    const Accounts& accounts = sys.accounts();
    json all = json::array();
    for (int i = 0; i < accounts.riderCount(); i++) {
        Rider* r = accounts.riderAt(i);
        if (status == "BLOCKED" && !r->blocked) continue;
        if (status == "ACTIVE" && r->blocked) continue;
        if (!matchesSearch(search, r->name + " " + r->phone)) continue;
        all.push_back(riderJson(*r));
    }
    DSTrace trace;
    sendOk(res, pageJson(all, page, pageSize), trace);
}

void ApiServer::getAdminRider(const Request& req, Response& res) {
    int adminId = 0;
    int id = 0;
    if (!authorize(req, res, Role::ADMIN, adminId) || !readIntParam(req, "id", id, res)) return;
    Rider* r = sys.accounts().findRider(id);
    if (r == NULL) {
        sendError(res, 404, "RIDER_NOT_FOUND", "No rider with id " + to_string(id));
        return;
    }
    json data = riderJson(*r);
    data["rides"] = historyJson(r->history, sys);
    DSTrace trace;
    sendOk(res, data, trace);
}

void ApiServer::postUpdateRider(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int id = 0;
    string name;
    string phone;
    if (!parseBody(req, res, body) || !readInt(body, "id", id, res) || !readString(body, "name", name, res) ||
        !readString(body, "phone", phone, res)) {
        return;
    }
    string password = body.contains("password") && body["password"].is_string() ? body["password"].get<string>() : "";
    DSTrace trace;
    replyResult(res, sys.accounts().updateRider(id, name, phone, password), trace, "admin");
}

void ApiServer::postBlockRider(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int id = 0;
    if (!parseBody(req, res, body) || !readInt(body, "id", id, res)) return;
    if (!body.contains("blocked") || !body["blocked"].is_boolean()) {
        sendError(res, 400, "MISSING_FIELD", "Field 'blocked' must be true or false");
        return;
    }
    DSTrace trace;
    OpResult r = sys.accounts().setRiderBlocked(id, body["blocked"].get<bool>());
    if (r.ok) sys.recordActivity("Admin: rider " + r.message);
    replyResult(res, r, trace, "admin");
}

void ApiServer::postDeleteRider(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    json body;
    int id = 0;
    if (!parseBody(req, res, body) || !readInt(body, "id", id, res)) return;
    DSTrace trace;
    OpResult r = sys.accounts().deleteRider(id, trace);
    if (r.ok) sys.recordActivity("Admin: rider " + r.message);
    replyResult(res, r, trace, "admin");
}

// one ride with its route and every bid that was made on it
void ApiServer::getAdminRide(const Request& req, Response& res) {
    int adminId = 0;
    int id = 0;
    if (!authorize(req, res, Role::ADMIN, adminId) || !readIntParam(req, "id", id, res)) return;
    Ride* r = sys.findRide(id);
    if (r == NULL) {
        sendError(res, 404, "RIDE_NOT_FOUND", "No ride with id " + to_string(id));
        return;
    }
    json data = rideJson(*r, sys);
    json bids = json::array();
    for (int i = 0; i < r->bidCount; i++) {
        Driver* d = sys.accounts().findDriver(r->bids[i].driverId);
        json b;
        b["driverId"] = r->bids[i].driverId;
        b["driverName"] = d != NULL ? d->name : "Deleted driver";
        b["price"] = r->bids[i].price;
        b["pickupKm"] = r->bids[i].pickupKm;
        b["won"] = r->bids[i].driverId == r->driverId;
        bids.push_back(b);
    }
    data["bids"] = bids;
    DSTrace trace;
    trace.add("HashTable", "find", "O(1) avg", "Ride #" + to_string(id) + " found by id");
    reply(res, data, trace, "admin");
}

void ApiServer::getActivity(const Request& req, Response& res) {
    int adminId = 0;
    if (!authorize(req, res, Role::ADMIN, adminId)) return;
    TraceLog& log = sys.activity();
    json list = json::array();
    for (int i = log.count() - 1; i >= 0 && (int)list.size() < 30; i--) {
        json item;
        item["time"] = log.at(i).time;
        item["text"] = log.at(i).detail;
        list.push_back(item);
    }
    json data;
    data["items"] = list;
    DSTrace trace;
    sendOk(res, data, trace);
}
