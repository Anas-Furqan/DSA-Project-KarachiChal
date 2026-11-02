#pragma once
// every open page keeps one live-update connection, so allow many worker threads
#define CPPHTTPLIB_THREAD_POOL_COUNT 64
#include "httplib.h"
#include "json.hpp"

#include <string>

#include "core/CityMap.h"
#include "core/DSTrace.h"
#include "core/Dijkstra.h"
#include "core/Models.h"

using namespace std;
using json = nlohmann::json;
using httplib::Request;
using httplib::Response;

void sendJson(Response& res, int status, const json& body);
json traceJson(const DSTrace& trace);
void sendOk(Response& res, const json& data, const DSTrace& trace);
void sendError(Response& res, int status, string code, string message);
void sendFailure(Response& res, const OpResult& r);

bool parseIntStrict(string s, int& out);
bool parseBody(const Request& req, Response& res, json& out);
bool readInt(const json& body, string key, int& out, Response& res);
bool readString(const json& body, string key, string& out, Response& res);
bool readIntParam(const Request& req, string key, int& out, Response& res);
bool checkArea(const CityMap& cityMap, int id, string label, Response& res);
string paramOrEmpty(const Request& req, string key);

json pathJson(const PathResult& p);
json pathNamesJson(const CityMap& cityMap, const PathResult& p);
json roadsJson(const PathResult& p);
