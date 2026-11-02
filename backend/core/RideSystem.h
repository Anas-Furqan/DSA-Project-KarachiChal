#pragma once
#include "core/HeapPicks.h"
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

const double DEMO_BID_SECONDS = 3.0;
const double DEMO_PICK_SECONDS = 4.0;
const int MAX_REASON_LENGTH = 120;

struct DriverPosition {
    double lat;
    double lng;
};

// The whole ride service: clock, event scheduler (MinHeap by time), ride requests,
// nearby drivers (MinHeap by distance) and bids (MinHeap by price).
// RideSystem.cpp: setup, clock, events, saving. RequestFlow.cpp: requests and bids.
// TripFlow.cpp: the trip, cancel and rating. RoadControl.cpp: traffic, blocks, undo.
// DemoTools.cpp: demo data.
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
    OpResult setSettings(const Settings& s);
    OpResult resetRides(DSTrace& trace);
    int findNearbyDrivers(int pickup, RideType type, bool anyType, double dist[], int ids[], double kms[], int maxCount,
                          DSTrace* trace, StepLog* log = NULL);
    int estimateFare(int pickup, int drop, RideType type, double& km, DSTrace* trace);

    OpResult requestRide(int riderId, int pickup, int drop, RideType type, int fare, DSTrace& trace);
    OpResult raiseFare(int riderId, int fare, DSTrace& trace);
    OpResult acceptBid(int riderId, int driverId, DSTrace& trace);
    OpResult placeBid(int driverId, int rideId, int price, DSTrace& trace);
    OpResult skipRequest(int driverId, int rideId, DSTrace& trace);
    OpResult cancelByRider(int riderId, string reason, DSTrace& trace);
    OpResult cancelByDriver(int driverId, string reason, DSTrace& trace);
    OpResult rateDriver(int riderId, int rideId, int stars, DSTrace& trace);
    OpResult rateRider(int driverId, int rideId, int stars, DSTrace& trace);
    OpResult goOnline(int driverId, int area, DSTrace& trace);
    OpResult goOffline(int driverId, DSTrace& trace);
    OpResult driverArrived(int driverId, DSTrace& trace);
    OpResult startTrip(int driverId, DSTrace& trace);
    OpResult completeTrip(int driverId, DSTrace& trace);
    OpResult approveDriver(int driverId, DSTrace& trace);
    OpResult rejectDriver(int driverId, string reason, DSTrace& trace);
    OpResult setTraffic(int from, int to, double factor, DSTrace& trace);
    OpResult setBlocked(int from, int to, bool blocked, DSTrace& trace);
    OpResult undoRoadChange(DSTrace& trace);
    OpResult addDemoDrivers(int count, DSTrace& trace);
    OpResult addDemoRides(int count, DSTrace& trace);

    int sortedBids(const Ride& r, Bid out[], int maxCount, StepLog* log = NULL) const;
    bool bidIsValid(const Ride& r, const Bid& b) const;
    int requestsFor(const Driver& d, int rideIds[], int maxCount) const;
    const Bid* findBid(const Ride& r, int driverId) const;
    double pickupKmFor(const Ride& r, int driverId) const;

    Ride* findRide(int id) const;
    int rideCount() const;
    Ride* rideAt(int i) const;
    DriverPosition positionOf(const Driver& d) const;
    double etaSeconds(const Driver& d) const;
    long long changeVersion() const;
    void touch();

    Accounts& accounts();
    const Accounts& accounts() const;
    CityMap& map();
    const CityMap& map() const;
    const MinHeap& events() const;
    const SurgeEngine& surge() const;
    const LinkedQueue& searchingQueue() const;
    const LinkedList& activeRides() const;
    const HashTable& rideTable() const;
    const Stack& undoStack() const;
    TraceLog& log();
    TraceLog& activity();
    void recordActivity(string text);

private:
    Accounts users;
    CityMap cityMap;
    MinHeap eventHeap;
    SurgeEngine surgeEngine;
    TraceLog traceLog;
    TraceLog activityLog;
    Settings config;
    string dataFolder;
    double clock;
    long long nextSeq;
    long long version;
    mt19937 rng;

    Ride** rides;
    int numRides;
    int rideCapacity;
    int nextRideId;
    HashTable rideIndex;
    HashTable pendingPerArea;
    LinkedList active;
    LinkedQueue searching;
    Stack roadUndo;
    int demoCounter;

    Ride* addRide(Ride* r);
    void clearRides();
    void loadRides(string& log);
    void saveRides();
    void handleEvent(const HeapItem& e, DSTrace& trace);
    void schedule(EventType type, Ride& r, double time, int extra, int version, DSTrace& trace);
    double legSeconds(int roadId) const;
    void startMotion(Driver& d, const PathResult& path);
    int nearestNode(const Driver& d) const;
    void setTrip(Ride& r, const PathResult& trip);
    void recomputeSurge();
    Driver* driverOrError(int driverId, OpResult& error);
    Ride* driverRide(Driver& d);

    void startSearch(Ride& r, DSTrace& trace);
    void closeSearch(Ride& r);
    void sendRequestTo(Ride& r, Driver& d, double km, DSTrace& trace);
    void addDriverToSearches(Driver& d, DSTrace& trace);
    Bid* bidOf(Ride& r, int driverId);
    void onRequestExpired(Ride& r, DSTrace& trace);
    void onDemoBid(Ride& r, int driverId, DSTrace& trace);
    void onDemoPick(Ride& r, DSTrace& trace);
    void releaseDriver(Driver& d, DSTrace& trace);
    void finishRide(Ride& r, RideStatus status, string reason, Role by, DSTrace& trace);
    void cancelWithReason(Ride& r, string reason, Role by, DSTrace& trace);
    void onReachedPickup(Ride& r, DSTrace& trace);
    void onReachedDrop(Ride& r, DSTrace& trace);

    OpResult applyRoadChange(int roadId, double factor, bool blocked, bool remember, DSTrace& trace);
    void onRoadChanged(int roadId, DSTrace& trace);
    void reroute(Ride& r, Driver& d, DSTrace& trace);
    bool tripUsesRoad(const Ride& r, int roadId) const;
    void loadRoads(string& log);
    void saveRoads();
    void loadSettings(string& log);
    void saveSettings();
    string freeDemoPhone();
};
