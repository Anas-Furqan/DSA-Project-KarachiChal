#pragma once
#include "json.hpp"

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

class ApiServer;
typedef void (ApiServer::*RouteHandler)(const httplib::Request&, httplib::Response&);

// REST API + static frontend. One mutex guards the ride system for the clock
// thread and every request. Handlers are split by portal: AuthRoutes.cpp,
// RiderRoutes.cpp, DriverRoutes.cpp, AdminRoutes.cpp and LabRoutes.cpp.
class ApiServer {
public:
    ApiServer(RideSystem& systemRef, string staticFolder);
    ~ApiServer();

    bool open(string host, int port);
    bool run();
    void stop();

private:
    RideSystem& sys;
    string staticDir;
    mutex sysMutex;
    bool running;
    thread clockThread;
    httplib::Server* http;

    bool isRunning();
    bool waitForChange(long long& lastSeen, string& message);
    void clockLoop();
    void registerRoutes();
    void addRoute(string method, string path, RouteHandler handler);
    bool authorize(const httplib::Request& req, httplib::Response& res, Role needed, int& userId);
    void reply(httplib::Response& res, const nlohmann::json& data, const DSTrace& trace, string source);
    void replyResult(httplib::Response& res, const OpResult& r, const DSTrace& trace, string source);

    void postRegisterRider(const httplib::Request& req, httplib::Response& res);
    void postRegisterDriver(const httplib::Request& req, httplib::Response& res);
    void postLogin(const httplib::Request& req, httplib::Response& res);
    void postLogout(const httplib::Request& req, httplib::Response& res);
    void getMe(const httplib::Request& req, httplib::Response& res);

    void getRiderQuote(const httplib::Request& req, httplib::Response& res);
    void postRiderRequest(const httplib::Request& req, httplib::Response& res);
    void postRiderRaise(const httplib::Request& req, httplib::Response& res);
    void postRiderAcceptBid(const httplib::Request& req, httplib::Response& res);
    void postRiderCancel(const httplib::Request& req, httplib::Response& res);
    void getRiderCurrent(const httplib::Request& req, httplib::Response& res);
    void postRiderRate(const httplib::Request& req, httplib::Response& res);
    void getRiderHistory(const httplib::Request& req, httplib::Response& res);
    void getRiderNearby(const httplib::Request& req, httplib::Response& res);

    void postDriverOnline(const httplib::Request& req, httplib::Response& res);
    void postDriverOffline(const httplib::Request& req, httplib::Response& res);
    void getDriverCurrent(const httplib::Request& req, httplib::Response& res);
    void postDriverBid(const httplib::Request& req, httplib::Response& res);
    void postDriverSkip(const httplib::Request& req, httplib::Response& res);
    void postDriverCancel(const httplib::Request& req, httplib::Response& res);
    void postDriverRateRider(const httplib::Request& req, httplib::Response& res);
    void postDriverArrived(const httplib::Request& req, httplib::Response& res);
    void postDriverStart(const httplib::Request& req, httplib::Response& res);
    void postDriverComplete(const httplib::Request& req, httplib::Response& res);
    void getDriverHistory(const httplib::Request& req, httplib::Response& res);

    void getPendingDrivers(const httplib::Request& req, httplib::Response& res);
    void postApproveDriver(const httplib::Request& req, httplib::Response& res);
    void postRejectDriver(const httplib::Request& req, httplib::Response& res);
    void getAdminDrivers(const httplib::Request& req, httplib::Response& res);
    void getAdminDriver(const httplib::Request& req, httplib::Response& res);
    void postCreateDriver(const httplib::Request& req, httplib::Response& res);
    void postUpdateDriver(const httplib::Request& req, httplib::Response& res);
    void postSuspendDriver(const httplib::Request& req, httplib::Response& res);
    void postDeleteDriver(const httplib::Request& req, httplib::Response& res);
    void getAdminRiders(const httplib::Request& req, httplib::Response& res);
    void getAdminRider(const httplib::Request& req, httplib::Response& res);
    void postUpdateRider(const httplib::Request& req, httplib::Response& res);
    void postBlockRider(const httplib::Request& req, httplib::Response& res);
    void postDeleteRider(const httplib::Request& req, httplib::Response& res);
    void getAdminRide(const httplib::Request& req, httplib::Response& res);
    void getActivity(const httplib::Request& req, httplib::Response& res);
    void getAdminRides(const httplib::Request& req, httplib::Response& res);
    void postAdminRoad(const httplib::Request& req, httplib::Response& res);
    void postAdminUndo(const httplib::Request& req, httplib::Response& res);
    void getAdminAnalytics(const httplib::Request& req, httplib::Response& res);
    void getAdminLive(const httplib::Request& req, httplib::Response& res);
    void getLeaderboard(const httplib::Request& req, httplib::Response& res);
    void postDemoDrivers(const httplib::Request& req, httplib::Response& res);
    void postDemoRides(const httplib::Request& req, httplib::Response& res);
    void postDemoSpeed(const httplib::Request& req, httplib::Response& res);
    void getSettings(const httplib::Request& req, httplib::Response& res);
    void postSettings(const httplib::Request& req, httplib::Response& res);
    void postResetRides(const httplib::Request& req, httplib::Response& res);

    void getMap(const httplib::Request& req, httplib::Response& res);
    void getSearch(const httplib::Request& req, httplib::Response& res);
    void getLearnDijkstra(const httplib::Request& req, httplib::Response& res);
    void getLearnHeap(const httplib::Request& req, httplib::Response& res);
    void getLearnAvl(const httplib::Request& req, httplib::Response& res);
    void getLearnBfs(const httplib::Request& req, httplib::Response& res);
    void getLearnTrie(const httplib::Request& req, httplib::Response& res);
    void getLearnHash(const httplib::Request& req, httplib::Response& res);
    void getLearnQueue(const httplib::Request& req, httplib::Response& res);
    void getLearnStack(const httplib::Request& req, httplib::Response& res);
    void getLearnList(const httplib::Request& req, httplib::Response& res);
    void getSnapshot(const httplib::Request& req, httplib::Response& res);
    void getTraceLog(const httplib::Request& req, httplib::Response& res);
    nlohmann::json heapSnapshot();
    nlohmann::json queueSnapshot();
    nlohmann::json candidateSnapshot();
    nlohmann::json trieSnapshot(string prefix);
    nlohmann::json avlSnapshot();
    nlohmann::json stackSnapshot();
};
