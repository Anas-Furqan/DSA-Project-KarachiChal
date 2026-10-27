#pragma once
#include <mutex>
#include <string>
#include <thread>

#include "core/RideSystem.h"

using namespace std;

namespace httplib {
class Server;
struct Request;
struct Response;
}

// REST API + static frontend. One mutex guards the ride system for the
// clock thread and every request handler. Handlers are split by portal
// into PublicRoutes.cpp, RiderRoutes.cpp, DriverRoutes.cpp and AdminRoutes.cpp.
class ApiServer {
public:
    ApiServer(RideSystem& systemRef, string staticFolder);
    ~ApiServer();

    bool run(string host, int port);
    void stop();

private:
    RideSystem& sys;
    string staticDir;
    mutex sysMutex;
    bool running;
    thread clockThread;
    httplib::Server* http;

    bool isRunning();
    void registerRoutes();
    void clockLoop();

    void getMap(const httplib::Request& req, httplib::Response& res);
    void getSearch(const httplib::Request& req, httplib::Response& res);
    void getQuote(const httplib::Request& req, httplib::Response& res);
    void getDryRun(const httplib::Request& req, httplib::Response& res);
    void getSnapshot(const httplib::Request& req, httplib::Response& res);
};
