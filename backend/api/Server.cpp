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

bool ApiServer::run(string host, int port) {
    registerRoutes();
    running = true;
    clockThread = thread(&ApiServer::clockLoop, this);
    bool ok = http->listen(host.c_str(), port);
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

// every handler locks the ride system; exceptions go to the exception handler below
void ApiServer::registerRoutes() {
    if (!staticDir.empty()) http->set_mount_point("/", staticDir);

    http->Get("/api/map", [this](const Request& req, Response& res) {
        lock_guard<mutex> lock(sysMutex);
        getMap(req, res);
    });
    http->Get("/api/search", [this](const Request& req, Response& res) {
        lock_guard<mutex> lock(sysMutex);
        getSearch(req, res);
    });
    http->Get("/api/route", [this](const Request& req, Response& res) {
        lock_guard<mutex> lock(sysMutex);
        getQuote(req, res);
    });
    http->Get("/api/dryrun/dijkstra", [this](const Request& req, Response& res) {
        lock_guard<mutex> lock(sysMutex);
        getDryRun(req, res);
    });
    http->Get("/api/ds/snapshot", [this](const Request& req, Response& res) {
        lock_guard<mutex> lock(sysMutex);
        getSnapshot(req, res);
    });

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
