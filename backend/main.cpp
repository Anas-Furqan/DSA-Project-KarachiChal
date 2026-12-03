#include <cstdio>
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

// an environment variable, or "" when it is not set
string envOr(const char* name) {
    const char* value = getenv(name);
    return value == NULL ? "" : string(value);
}

bool copyFile(string from, string to) {
    ifstream in(from.c_str(), ios::binary);
    ofstream out(to.c_str(), ios::binary);
    if (!in || !out) return false;
    out << in.rdbuf();
    return out.good();
}

// the files the server saves; data/demo has a clean copy of each
const int DATA_FILE_COUNT = 5;
string DATA_FILES[DATA_FILE_COUNT] = {"users.json", "drivers.json", "rides.json", "roads.json", "settings.json"};

// an empty data folder (fresh clone, or a restarted Space) gets the demo data
bool prepareDataFolder(string folder) {
    string testPath = folder + "write_test.tmp";
    ofstream test(testPath.c_str());
    if (!test) {
        cerr << "Data folder " << folder << " is missing or not writable." << endl;
        return false;
    }
    test.close();
    remove(testPath.c_str());

    for (int i = 0; i < DATA_FILE_COUNT; i++) {
        if (fileExists(folder + DATA_FILES[i])) return true;
    }
    string demoPath = findPath("data/demo/users.json");
    if (demoPath.empty()) return true;
    string demoFolder = demoPath.substr(0, demoPath.size() - string("users.json").size());
    for (int i = 0; i < DATA_FILE_COUNT; i++) {
        if (!copyFile(demoFolder + DATA_FILES[i], folder + DATA_FILES[i])) {
            cerr << "Could not copy " << demoFolder << DATA_FILES[i] << " into " << folder << endl;
            return false;
        }
    }
    cout << "Data folder was empty, copied the demo data into " << folder << endl;
    return true;
}

int main(int argc, char** argv) {
    // port: command line, then the PORT variable (Docker sets 7860), then 8080
    int port = 8080;
    string portText = argc > 1 ? string(argv[1]) : envOr("PORT");
    if (!portText.empty()) {
        port = atoi(portText.c_str());
        if (port <= 0 || port > 65535) {
            cerr << "Invalid port: " << portText << endl;
            return 1;
        }
    }

    // admin password: the ADMIN_PASSWORD variable; admin123 only when it is not set (local runs)
    const char* adminValue = getenv("ADMIN_PASSWORD");
    string adminPassword = adminValue == NULL ? "admin123" : string(adminValue);
    if (adminPassword.size() < 6) {
        cerr << "ADMIN_PASSWORD must be at least 6 characters." << endl;
        cerr << "  On Hugging Face, add it as a secret in the Space settings." << endl;
        return 1;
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

    // data folder: the DATA_DIR variable (Docker uses /data), otherwise the folder of the map
    string dataFolder = envOr("DATA_DIR");
    if (dataFolder.empty()) {
        dataFolder = mapPath.substr(0, mapPath.size() - string("karachi_map.json").size());
    } else if (dataFolder[dataFolder.size() - 1] != '/' && dataFolder[dataFolder.size() - 1] != '\\') {
        dataFolder += "/";
    }
    if (!prepareDataFolder(dataFolder)) return 1;

    RideSystem* sys = new RideSystem();
    sys->accounts().setAdminPassword(adminPassword);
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
