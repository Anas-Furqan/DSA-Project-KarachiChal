#pragma once
#include <random>
#include <string>

#include "core/Accounts.h"
#include "core/CityMap.h"
#include "core/DSTrace.h"
#include "core/Dijkstra.h"
#include "core/Models.h"
#include "core/SurgeEngine.h"
#include "core/TraceLog.h"
#include "ds/HashTable.h"
#include "ds/LinkedList.h"
#include "ds/LinkedQueue.h"
#include "ds/MinHeap.h"
#include "ds/Stack.h"

using namespace std;

const double OFFER_SECONDS = 30.0;
const double DEMO_ACCEPT_SECONDS = 2.0;

struct DriverPosition {
    double lat;
    double lng;
};

// The whole ride service: clock, event scheduler (MinHeap by time), rides,
// offers with a candidate heap per ride, and the waiting queue.
// RideSystem.cpp: setup, clock, events, saving. RideActions.cpp: rider and driver actions.
// RoadControl.cpp: admin traffic / blocks, undo stack and re-routing. DemoTools.cpp: demo data.
class RideSystem {
public:
    RideSystem();
    ~RideSystem();

    bool init(string mapFile, string folder, string& error, string& log);
    void advance(double realSeconds);
    double now() const;
    int getDemoSpeed() const;
    bool setDemoSpeed(int speed);
    const Settings& settings() const;
    int findNearbyDrivers(int pickup, RideType type, bool anyType, double dist[], int ids[], double kms[], int maxCount,
                          DSTrace* trace);

    OpResult book(int riderId, int pickup, int drop, RideType type, DSTrace& trace);
    OpResult cancelRide(int riderId, DSTrace& trace);
    OpResult rateRide(int riderId, int rideId, int stars, DSTrace& trace);
    OpResult goOnline(int driverId, int area, DSTrace& trace);
    OpResult goOffline(int driverId, DSTrace& trace);
    OpResult acceptOffer(int driverId, DSTrace& trace);
    OpResult rejectOffer(int driverId, DSTrace& trace);
    OpResult driverArrived(int driverId, DSTrace& trace);
    OpResult startTrip(int driverId, DSTrace& trace);
    OpResult completeTrip(int driverId, DSTrace& trace);
    OpResult approveDriver(int driverId, DSTrace& trace);
    OpResult rejectDriver(int driverId, DSTrace& trace);
    OpResult setTraffic(int from, int to, double factor, DSTrace& trace);
    OpResult setBlocked(int from, int to, bool blocked, DSTrace& trace);
    OpResult undoRoadChange(DSTrace& trace);
    OpResult addDemoDrivers(int count, DSTrace& trace);
    OpResult addDemoRides(int count, DSTrace& trace);

    Ride* findRide(int id) const;
    int rideCount() const;
    Ride* rideAt(int i) const;
    DriverPosition positionOf(const Driver& d) const;
    double etaSeconds(const Driver& d) const;

    Accounts& accounts();
    const Accounts& accounts() const;
    CityMap& map();
    const CityMap& map() const;
    const MinHeap& events() const;
    const SurgeEngine& surge() const;
    const LinkedQueue& waitingQueue() const;
    const LinkedList& activeRides() const;
    const HashTable& rideTable() const;
    const Stack& undoStack() const;
    TraceLog& log();

private:
    Accounts users;
    CityMap cityMap;
    MinHeap eventHeap;
    SurgeEngine surgeEngine;
    TraceLog traceLog;
    string dataFolder;
    double clock;
    long long nextSeq;
    Settings config;
    mt19937 rng;

    Ride** rides;
    int numRides;
    int rideCapacity;
    int nextRideId;
    HashTable rideIndex;
    HashTable pendingPerArea;
    LinkedList active;
    LinkedQueue waiting;
    Stack roadUndo;
    int demoCounter;

    Ride* addRide(Ride* r);
    void clearRides();
    void loadRides(string& log);
    void saveRides();
    void handleEvent(const HeapItem& e, DSTrace& trace);
    void schedule(EventType type, Ride& r, double time, DSTrace& trace);
    double legSeconds(int roadId) const;
    void startMotion(Driver& d, const PathResult& path);
    int nearestNode(const Driver& d) const;
    void setTrip(Ride& r, const PathResult& trip);
    void recomputeSurge();

    void startOffers(Ride& r, DSTrace& trace);
    bool offerNext(Ride& r, DSTrace& trace);
    void clearCandidates(Ride& r);
    void serveWaitingQueue(DSTrace& trace);
    void releaseDriver(Driver& d, DSTrace& trace);
    void finishRide(Ride& r, RideStatus status, string reason, DSTrace& trace);
    void cancelWithReason(Ride& r, string reason, DSTrace& trace);
    void onReachedPickup(Ride& r, DSTrace& trace);
    void onReachedDrop(Ride& r, DSTrace& trace);
    Driver* driverOrError(int driverId, OpResult& error);

    OpResult applyRoadChange(int roadId, double factor, bool blocked, bool remember, DSTrace& trace);
    void onRoadChanged(int roadId, DSTrace& trace);
    void reroute(Ride& r, Driver& d, DSTrace& trace);
    bool tripUsesRoad(const Ride& r, int roadId) const;
    void loadRoads(string& log);
    void saveRoads();
    string freeDemoPhone();
};
