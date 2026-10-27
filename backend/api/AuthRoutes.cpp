#include "api/JsonUtil.h"

#include "api/Server.h"
#include "api/Views.h"

using namespace std;

void ApiServer::postRegisterRider(const Request& req, Response& res) {
    json body;
    string name;
    string phone;
    string password;
    if (!parseBody(req, res, body)) return;
    if (!readString(body, "name", name, res) || !readString(body, "phone", phone, res) ||
        !readString(body, "password", password, res)) {
        return;
    }
    DSTrace trace;
    trace.add("HashTable", "find", "O(1) avg", "Is phone " + phone + " already registered?");
    OpResult r = sys.accounts().registerRider(name, phone, password, false);
    if (r.ok) trace.add("HashTable", "insert", "O(1) avg", "New rider #" + to_string(r.id) + " saved by phone");
    replyResult(res, r, trace, "rider");
}

void ApiServer::postRegisterDriver(const Request& req, Response& res) {
    json body;
    string name;
    string phone;
    string password;
    string type;
    string plate;
    int homeArea = 0;
    if (!parseBody(req, res, body)) return;
    if (!readString(body, "name", name, res) || !readString(body, "phone", phone, res) ||
        !readString(body, "password", password, res) || !readString(body, "vehicleType", type, res) ||
        !readString(body, "plate", plate, res) || !readInt(body, "homeArea", homeArea, res)) {
        return;
    }
    DSTrace trace;
    trace.add("HashTable", "find", "O(1) avg", "Is phone " + phone + " or plate " + Accounts::normalizePlate(plate) + " taken?");
    OpResult r = sys.accounts().registerDriver(name, phone, password, type, plate, homeArea, sys.map().areaCount(), false);
    if (r.ok) trace.add("LinkedQueue", "enqueue", "O(1)", "Driver #" + to_string(r.id) + " waits for admin approval");
    replyResult(res, r, trace, "driver");
}

void ApiServer::postLogin(const Request& req, Response& res) {
    json body;
    string phone;
    string password;
    if (!parseBody(req, res, body)) return;
    if (!readString(body, "phone", phone, res) || !readString(body, "password", password, res)) return;
    DSTrace trace;
    string token;
    Role role = Role::NONE;
    int userId = 0;
    OpResult r = sys.accounts().login(phone, password, token, role, userId);
    trace.add("HashTable", "find", "O(1) avg", "Login lookup by phone: " + string(r.ok ? "found" : "failed"));
    if (!r.ok) {
        replyResult(res, r, trace, "login");
        return;
    }
    trace.add("HashTable", "insert", "O(1) avg", "New session for " + roleName(role) + " #" + to_string(userId));
    json data;
    data["token"] = token;
    data["role"] = roleName(role);
    data["userId"] = userId;
    reply(res, data, trace, roleName(role));
}

void ApiServer::postLogout(const Request& req, Response& res) {
    string header = req.get_header_value("Authorization");
    string token = header.rfind("Bearer ", 0) == 0 ? header.substr(7) : header;
    sys.accounts().logout(token);
    DSTrace trace;
    trace.add("HashTable", "erase", "O(1) avg", "Session removed");
    json data;
    data["message"] = "Logged out";
    reply(res, data, trace, "logout");
}

void ApiServer::getMe(const Request& req, Response& res) {
    string header = req.get_header_value("Authorization");
    string token = header.rfind("Bearer ", 0) == 0 ? header.substr(7) : header;
    Role role = Role::NONE;
    int userId = 0;
    SessionCheck check = sys.accounts().checkSession(token, role, userId);
    if (check != SessionCheck::OK) {
        sendError(res, 401, check == SessionCheck::EXPIRED ? "SESSION_EXPIRED" : "NOT_LOGGED_IN", "Please log in");
        return;
    }
    json data;
    data["role"] = roleName(role);
    data["userId"] = userId;
    if (role == Role::RIDER && sys.accounts().findRider(userId) != NULL) {
        data["user"] = riderJson(*sys.accounts().findRider(userId));
    } else if (role == Role::DRIVER && sys.accounts().findDriver(userId) != NULL) {
        data["user"] = driverProfileJson(*sys.accounts().findDriver(userId), sys);
    } else {
        json admin;
        admin["name"] = "Admin";
        data["user"] = admin;
    }
    DSTrace trace;
    sendOk(res, data, trace);
}
