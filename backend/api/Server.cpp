#include "api/JsonUtil.h"

#include <chrono>

#include "api/Server.h"

using namespace std;

ApiServer::ApiServer(RideSystem& systemRef, string staticFolder) : sys(systemRef), staticDir(staticFolder) {
    running = false;
    http = new httplib::Server();
}

ApiServer::~ApiServer() {
    stop();
    if (clockThread.joinable()) clockThread.join();
    delete http;
}

bool ApiServer::isRunning() {
    lock_guard<mutex> lock(sysMutex);
    return running;
}

void ApiServer::clockLoop() {
    chrono::steady_clock::time_point last = chrono::steady_clock::now();
    while (isRunning()) {
        this_thread::sleep_for(chrono::milliseconds(100));
        chrono::steady_clock::time_point current = chrono::steady_clock::now();
        chrono::duration<double> elapsed = current - last;
        last = current;
        lock_guard<mutex> lock(sysMutex);
        sys.advance(elapsed.count());
    }
}

// a second server must not share the port (httplib's default lets it on Windows and Linux)
void exclusivePort(socket_t sock) {
    int on = 1;
#ifdef _WIN32
    setsockopt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&on, sizeof(on));
#else
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char*)&on, sizeof(on));
#endif
}

bool ApiServer::open(string host, int port) {
    registerRoutes();
    http->set_socket_options(exclusivePort);
    return http->bind_to_port(host.c_str(), port);
}

bool ApiServer::run() {
    running = true;
    clockThread = thread(&ApiServer::clockLoop, this);
    bool ok = http->listen_after_bind();
    {
        lock_guard<mutex> lock(sysMutex);
        running = false;
    }
    if (clockThread.joinable()) clockThread.join();
    return ok;
}

void ApiServer::stop() {
    {
        lock_guard<mutex> lock(sysMutex);
        running = false;
    }
    if (http != NULL) http->stop();
}

// waits up to 15 s for the change version to move; sends a ping if nothing happened
bool ApiServer::waitForChange(long long& lastSeen, string& message) {
    for (int step = 0; step < 300; step++) {
        long long current = 0;
        {
            lock_guard<mutex> lock(sysMutex);
            if (!running) return false;
            current = sys.changeVersion();
        }
        if (current != lastSeen) {
            lastSeen = current;
            message = "event: change\ndata: " + to_string(current) + "\n\n";
            return true;
        }
        this_thread::sleep_for(chrono::milliseconds(50));
    }
    message = ": ping\n\n";
    return true;
}

// every handler runs while holding the lock, so two requests can never change a ride at the same time
void ApiServer::addRoute(string method, string path, RouteHandler handler) {
    if (method == "GET") {
        http->Get(path, [this, handler](const Request& req, Response& res) {
            lock_guard<mutex> lock(sysMutex);
            (this->*handler)(req, res);
        });
    } else {
        http->Post(path, [this, handler](const Request& req, Response& res) {
            lock_guard<mutex> lock(sysMutex);
            (this->*handler)(req, res);
        });
    }
}

void ApiServer::reply(Response& res, const json& data, const DSTrace& trace, string source) {
    sys.log().addAll(trace, source);
    sendOk(res, data, trace);
}

void ApiServer::replyResult(Response& res, const OpResult& r, const DSTrace& trace, string source) {
    sys.log().addAll(trace, source);
    sys.touch();
    if (!r.ok) {
        sendFailure(res, r);
        return;
    }
    json data;
    data["id"] = r.id;
    data["message"] = r.message;
    sendOk(res, data, trace);
}

// token comes in the header "Authorization: Bearer <token>"
bool ApiServer::authorize(const Request& req, Response& res, Role needed, int& userId) {
    string header = req.get_header_value("Authorization");
    string token = header.rfind("Bearer ", 0) == 0 ? header.substr(7) : header;
    Role role = Role::NONE;
    SessionCheck check = sys.accounts().checkSession(token, role, userId);
    if (check == SessionCheck::EXPIRED) {
        sendError(res, 401, "SESSION_EXPIRED", "Your session expired, please log in again");
        return false;
    }
    if (check == SessionCheck::MISSING) {
        sendError(res, 401, "NOT_LOGGED_IN", "Please log in first");
        return false;
    }
    if (role != needed) {
        sendError(res, 403, "FORBIDDEN", "This action is only for " + roleName(needed) + "s");
        return false;
    }
    return true;
}

void ApiServer::registerRoutes() {
    if (!staticDir.empty()) http->set_mount_point("/", staticDir);

    addRoute("POST", "/api/auth/register-rider", &ApiServer::postRegisterRider);
    addRoute("POST", "/api/auth/register-driver", &ApiServer::postRegisterDriver);
    addRoute("POST", "/api/auth/login", &ApiServer::postLogin);
    addRoute("POST", "/api/auth/logout", &ApiServer::postLogout);
    addRoute("GET", "/api/auth/me", &ApiServer::getMe);

    addRoute("GET", "/api/rider/quote", &ApiServer::getRiderQuote);
    addRoute("POST", "/api/rider/request", &ApiServer::postRiderRequest);
    addRoute("POST", "/api/rider/raise", &ApiServer::postRiderRaise);
    addRoute("POST", "/api/rider/accept-bid", &ApiServer::postRiderAcceptBid);
    addRoute("POST", "/api/rider/cancel", &ApiServer::postRiderCancel);
    addRoute("GET", "/api/rider/current", &ApiServer::getRiderCurrent);
    addRoute("POST", "/api/rider/rate", &ApiServer::postRiderRate);
    addRoute("GET", "/api/rider/history", &ApiServer::getRiderHistory);
    addRoute("GET", "/api/rider/nearby", &ApiServer::getRiderNearby);

    addRoute("POST", "/api/driver/online", &ApiServer::postDriverOnline);
    addRoute("POST", "/api/driver/offline", &ApiServer::postDriverOffline);
    addRoute("GET", "/api/driver/current", &ApiServer::getDriverCurrent);
    addRoute("POST", "/api/driver/bid", &ApiServer::postDriverBid);
    addRoute("POST", "/api/driver/skip", &ApiServer::postDriverSkip);
    addRoute("POST", "/api/driver/cancel", &ApiServer::postDriverCancel);
    addRoute("POST", "/api/driver/rate-rider", &ApiServer::postDriverRateRider);
    addRoute("POST", "/api/driver/arrived", &ApiServer::postDriverArrived);
    addRoute("POST", "/api/driver/start", &ApiServer::postDriverStart);
    addRoute("POST", "/api/driver/complete", &ApiServer::postDriverComplete);
    addRoute("GET", "/api/driver/history", &ApiServer::getDriverHistory);

    addRoute("GET", "/api/admin/pending-drivers", &ApiServer::getPendingDrivers);
    addRoute("POST", "/api/admin/approve", &ApiServer::postApproveDriver);
    addRoute("POST", "/api/admin/reject", &ApiServer::postRejectDriver);
    addRoute("GET", "/api/admin/drivers", &ApiServer::getAdminDrivers);
    addRoute("GET", "/api/admin/driver", &ApiServer::getAdminDriver);
    addRoute("POST", "/api/admin/drivers/create", &ApiServer::postCreateDriver);
    addRoute("POST", "/api/admin/drivers/update", &ApiServer::postUpdateDriver);
    addRoute("POST", "/api/admin/drivers/suspend", &ApiServer::postSuspendDriver);
    addRoute("POST", "/api/admin/drivers/delete", &ApiServer::postDeleteDriver);
    addRoute("GET", "/api/admin/riders", &ApiServer::getAdminRiders);
    addRoute("GET", "/api/admin/rider", &ApiServer::getAdminRider);
    addRoute("POST", "/api/admin/riders/update", &ApiServer::postUpdateRider);
    addRoute("POST", "/api/admin/riders/block", &ApiServer::postBlockRider);
    addRoute("POST", "/api/admin/riders/delete", &ApiServer::postDeleteRider);
    addRoute("GET", "/api/admin/ride", &ApiServer::getAdminRide);
    addRoute("GET", "/api/admin/activity", &ApiServer::getActivity);
    addRoute("GET", "/api/admin/rides", &ApiServer::getAdminRides);
    addRoute("POST", "/api/admin/road", &ApiServer::postAdminRoad);
    addRoute("POST", "/api/admin/undo", &ApiServer::postAdminUndo);
    addRoute("GET", "/api/admin/analytics", &ApiServer::getAdminAnalytics);
    addRoute("GET", "/api/admin/live", &ApiServer::getAdminLive);
    addRoute("GET", "/api/admin/leaderboard", &ApiServer::getLeaderboard);
    addRoute("POST", "/api/admin/demo/drivers", &ApiServer::postDemoDrivers);
    addRoute("POST", "/api/admin/demo/rides", &ApiServer::postDemoRides);
    addRoute("POST", "/api/admin/demo/speed", &ApiServer::postDemoSpeed);
    addRoute("GET", "/api/admin/settings", &ApiServer::getSettings);
    addRoute("POST", "/api/admin/settings", &ApiServer::postSettings);
    addRoute("POST", "/api/admin/reset-rides", &ApiServer::postResetRides);

    // live updates (server-sent events); EventSource cannot send headers, so the token is in the URL
    http->Get("/api/events", [this](const Request& req, Response& res) {
        Role role = Role::NONE;
        int userId = 0;
        SessionCheck check = SessionCheck::MISSING;
        {
            lock_guard<mutex> lock(sysMutex);
            check = sys.accounts().checkSession(paramOrEmpty(req, "token"), role, userId);
        }
        if (check != SessionCheck::OK) {
            sendError(res, 401, "NOT_LOGGED_IN", "Please log in first");
            return;
        }
        long long lastSeen = -1;
        res.set_header("Cache-Control", "no-cache");
        res.set_chunked_content_provider("text/event-stream", [this, lastSeen](size_t, httplib::DataSink& sink) mutable {
            string message;
            if (!waitForChange(lastSeen, message)) return false;
            return sink.write(message.c_str(), message.size());
        });
    });

    addRoute("GET", "/api/map", &ApiServer::getMap);
    addRoute("GET", "/api/search", &ApiServer::getSearch);
    addRoute("GET", "/api/learn/dijkstra/dryrun", &ApiServer::getLearnDijkstra);
    addRoute("GET", "/api/learn/heap/dryrun", &ApiServer::getLearnHeap);
    addRoute("GET", "/api/learn/avl/dryrun", &ApiServer::getLearnAvl);
    addRoute("GET", "/api/learn/bfs/dryrun", &ApiServer::getLearnBfs);
    addRoute("GET", "/api/learn/trie/dryrun", &ApiServer::getLearnTrie);
    addRoute("GET", "/api/learn/hash/dryrun", &ApiServer::getLearnHash);
    addRoute("GET", "/api/learn/queue/dryrun", &ApiServer::getLearnQueue);
    addRoute("GET", "/api/learn/stack/dryrun", &ApiServer::getLearnStack);
    addRoute("GET", "/api/learn/list/dryrun", &ApiServer::getLearnList);
    addRoute("GET", "/api/ds/snapshot", &ApiServer::getSnapshot);
    addRoute("GET", "/api/lab/trace", &ApiServer::getTraceLog);

    http->set_exception_handler([](const Request&, Response& res, exception_ptr) {
        sendError(res, 500, "INTERNAL", "Internal server error");
    });
    // only fills responses that have no body yet (unknown routes, missing files)
    http->set_error_handler([](const Request& req, Response& res) {
        if (!res.body.empty()) return;
        if (req.path.rfind("/api/", 0) == 0) {
            sendError(res, res.status, "NOT_FOUND", "Unknown API route " + req.path);
        } else {
            res.set_content("Not found", "text/plain");
        }
    });
}
