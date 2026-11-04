#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

#include "api/Server.h"
#include "core/RideSystem.h"

using namespace std;

bool fileExists(string path) {
    ifstream f(path.c_str());
    return f.good();
}

// works from the project root and from build/
string findPath(string relative) {
    string prefixes[3] = {"", "../", "../../"};
    for (int i = 0; i < 3; i++) {
        if (fileExists(prefixes[i] + relative)) return prefixes[i] + relative;
    }
    return "";
}

int main(int argc, char** argv) {
    int port = 8080;
    if (argc > 1) {
        port = atoi(argv[1]);
        if (port <= 0 || port > 65535) {
            cerr << "Invalid port: " << argv[1] << endl;
            return 1;
        }
    }

    string mapPath = findPath("data/karachi_map.json");
    string indexPath = findPath("frontend/index.html");
    if (mapPath.empty()) {
        cerr << "Cannot find data/karachi_map.json, run from the project root." << endl;
        return 1;
    }
    string staticDir = "";
    if (!indexPath.empty()) staticDir = indexPath.substr(0, indexPath.size() - string("/index.html").size());
    if (staticDir.empty()) cerr << "Warning: frontend/ not found, serving API only." << endl;

    RideSystem* sys = new RideSystem();
    string dataFolder = mapPath.substr(0, mapPath.size() - string("karachi_map.json").size());
    string error;
    string log;
    if (!sys->init(mapPath, dataFolder, error, log)) {
        cerr << "Map error: " << error << endl;
        delete sys;
        return 1;
    }
    if (!log.empty()) cerr << log;
    cout << "KarachiChal: " << sys->map().areaCount() << " areas, " << sys->map().graph().roadCount() << " roads, "
         << sys->accounts().driverCount() << " drivers, " << sys->accounts().riderCount() << " riders, " << sys->rideCount()
         << " rides" << endl;

    ApiServer* server = new ApiServer(*sys, staticDir);
    if (!server->open("0.0.0.0", port)) {
        cerr << endl;
        cerr << "ERROR: port " << port << " is already in use." << endl;
        cerr << "  Another KarachiChal server (or another program) is running on it." << endl;
#ifdef _WIN32
        cerr << "  Close that window, or stop it with:  taskkill /IM karachichal.exe /F" << endl;
        cerr << "  Or start on another port:  build\\karachichal.exe 8081" << endl;
#else
        cerr << "  Stop it with:  pkill karachichal" << endl;
        cerr << "  Or start on another port:  ./build/karachichal 8081" << endl;
#endif
        delete server;
        delete sys;
        return 1;
    }
    cout << "Open http://localhost:" << port << endl;
    bool ok = server->run();
    delete server;
    delete sys;
    return ok ? 0 : 1;
}
