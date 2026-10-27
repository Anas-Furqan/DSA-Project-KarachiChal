#include "api/JsonUtil.h"
#include <cstdlib>

using namespace std;

void sendJson(Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json");
}

json traceJson(const DSTrace& trace) {
    json list = json::array();
    for (TraceNode* t = trace.getHead(); t != NULL; t = t->next) {
        json entry;
        entry["ds"] = t->ds;
        entry["op"] = t->op;
        entry["complexity"] = t->complexity;
        entry["detail"] = t->detail;
        list.push_back(entry);
    }
    return list;
}

void sendOk(Response& res, const json& data, const DSTrace& trace) {
    json body;
    body["ok"] = true;
    body["data"] = data;
    body["trace"] = traceJson(trace);
    body["truncated"] = trace.isTruncated();
    sendJson(res, 200, body);
}

void sendError(Response& res, int status, string code, string message) {
    json body;
    body["ok"] = false;
    body["error"] = message;
    body["code"] = code;
    sendJson(res, status, body);
}

void sendFailure(Response& res, const OpResult& r) {
    sendError(res, r.httpStatus, r.code, r.message);
}

// optional '-', then 1 to 9 digits, nothing else
bool parseIntStrict(string s, int& out) {
    int start = 0;
    if (!s.empty() && s[0] == '-') start = 1;
    int digits = (int)s.size() - start;
    if (digits < 1 || digits > 9) return false;
    for (int i = start; i < (int)s.size(); i++) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    out = atoi(s.c_str());
    return true;
}

bool parseBody(const Request& req, Response& res, json& out) {
    try {
        out = json::parse(req.body);
    } catch (exception& e) {
        sendError(res, 400, "BAD_JSON", "Request body is not valid JSON");
        return false;
    }
    if (!out.is_object()) {
        sendError(res, 400, "BAD_JSON", "Request body must be a JSON object");
        return false;
    }
    return true;
}

// accepts 7 or "7"
bool readInt(const json& body, string key, int& out, Response& res) {
    if (!body.contains(key) || body[key].is_null()) {
        sendError(res, 400, "MISSING_FIELD", "Field '" + key + "' is required");
        return false;
    }
    json v = body[key];
    if (v.is_number_integer()) {
        long long x = v.get<long long>();
        if (x >= -1000000000LL && x <= 1000000000LL) {
            out = (int)x;
            return true;
        }
    } else if (v.is_string() && parseIntStrict(v.get<string>(), out)) {
        return true;
    }
    sendError(res, 400, "INVALID_FIELD", "Field '" + key + "' must be an integer");
    return false;
}

bool readString(const json& body, string key, string& out, Response& res) {
    if (!body.contains(key) || !body[key].is_string()) {
        sendError(res, 400, "MISSING_FIELD", "Field '" + key + "' is required");
        return false;
    }
    out = body[key].get<string>();
    return true;
}

bool readIntParam(const Request& req, string key, int& out, Response& res) {
    if (!req.has_param(key) || req.get_param_value(key).empty()) {
        sendError(res, 400, "MISSING_FIELD", "Query parameter '" + key + "' is required");
        return false;
    }
    if (!parseIntStrict(req.get_param_value(key), out)) {
        sendError(res, 400, "INVALID_FIELD", "Query parameter '" + key + "' must be an integer");
        return false;
    }
    return true;
}

bool checkArea(const CityMap& cityMap, int id, string label, Response& res) {
    if (cityMap.isValidArea(id)) return true;
    sendError(res, 400, "INVALID_AREA", "Unknown " + label + " area id " + to_string(id));
    return false;
}

string paramOrEmpty(const Request& req, string key) {
    if (!req.has_param(key)) return "";
    return req.get_param_value(key);
}

json pathJson(const PathResult& p) {
    json list = json::array();
    for (int i = 0; i < p.nodeCount; i++) list.push_back(p.nodes[i]);
    return list;
}

json pathNamesJson(const CityMap& cityMap, const PathResult& p) {
    json list = json::array();
    for (int i = 0; i < p.nodeCount; i++) list.push_back(cityMap.areaName(p.nodes[i]));
    return list;
}

json roadsJson(const PathResult& p) {
    json list = json::array();
    for (int i = 0; i + 1 < p.nodeCount; i++) list.push_back(p.roads[i]);
    return list;
}
