#include "core/RideSystem.h"
#include <chrono>

#include "core/Storage.h"

using namespace std;

RideSystem::RideSystem() {
    dataFolder = "data/";
    clock = 0;
    nextSeq = 0;
    version = 0;
    config = defaultSettings();
    rideCapacity = 64;
    rides = new Ride*[rideCapacity];
    numRides = 0;
    nextRideId = 1001;
    demoCounter = 0;
    rng.seed((unsigned)chrono::steady_clock::now().time_since_epoch().count());
}

RideSystem::~RideSystem() {
    clearRides();
    delete[] rides;
}

void RideSystem::clearRides() {
    for (int i = 0; i < numRides; i++) {
        delete rides[i]->bidHeap;
        delete[] rides[i]->pickupDist;
        delete rides[i];
    }
    numRides = 0;
    nextRideId = 1001;
    rideIndex.clear();
    pendingPerArea.clear();
    active.clear();
    searching.clear();
}

bool RideSystem::init(string mapFile, string folder, string& error, string& log) {
    if (!cityMap.loadFromFile(mapFile, error)) return false;
    dataFolder = folder;
    surgeEngine.reset(cityMap.areaCount());
    roadUndo.clear();
    loadSettings(log);
    loadRoads(log);
    users.setDataFolder(folder);
    users.load(log);
    clearRides();
    loadRides(log);
    return true;
}

Ride* RideSystem::addRide(Ride* r) {
    if (numRides == rideCapacity) {
        Ride** bigger = new Ride*[rideCapacity * 2];
        for (int i = 0; i < numRides; i++) bigger[i] = rides[i];
        delete[] rides;
        rides = bigger;
        rideCapacity = rideCapacity * 2;
    }
    rides[numRides] = r;
    rideIndex.insert(r->id, numRides);
    numRides++;
    if (r->id >= nextRideId) nextRideId = r->id + 1;
    return r;
}

void RideSystem::advance(double realSeconds) {
    if (realSeconds <= 0) return;
    double target = clock + realSeconds;
    DSTrace trace;
    HeapItem e;
    while (eventHeap.peek(e) && e.key <= target) {
        eventHeap.popMin(e);
        if (e.key > clock) clock = e.key;
        handleEvent(e, trace);
    }
    clock = target;
    recomputeSurge();
    if (trace.size() > 0) {
        traceLog.addAll(trace, "clock");
        touch();
    }
}

// each event carries a version; if the ride (or the bid) changed since, the event is stale
void RideSystem::handleEvent(const HeapItem& e, DSTrace& trace) {
    EventType type = (EventType)e.type;
    Ride* r = findRide(e.value);
    bool stale = r == NULL;
    if (!stale && (type == EventType::BID_EXPIRE || type == EventType::DEMO_BID)) {
        Bid* b = bidOf(*r, e.extra);
        if (type == EventType::BID_EXPIRE) stale = b == NULL || b->version != e.version || !b->active;
        if (type == EventType::DEMO_BID) stale = r->status != RideStatus::SEARCHING;
    } else if (!stale) {
        stale = r->eventVersion != e.version;
    }
    if (stale) {
        trace.add("MinHeap", "popMin", "O(log n)", "Stale " + eventTypeName(type) + " for ride #" + to_string(e.value) + " ignored");
        return;
    }
    trace.add("MinHeap", "popMin", "O(log n)", eventTypeName(type) + " for ride #" + to_string(r->id));
    if (type == EventType::REQUEST_EXPIRE && r->status == RideStatus::SEARCHING) {
        onRequestExpired(*r, trace);
    } else if (type == EventType::BID_EXPIRE) {
        Bid* b = bidOf(*r, e.extra);
        b->active = false;
        trace.add("MinHeap", "lazyDelete", "O(1)", "Bid from driver #" + to_string(e.extra) + " expired, it is skipped when popped");
    } else if (type == EventType::DEMO_BID) {
        onDemoBid(*r, e.extra, trace);
    } else if (type == EventType::DEMO_PICK && r->status == RideStatus::SEARCHING) {
        onDemoPick(*r, trace);
    } else if (type == EventType::REACHED_PICKUP && r->status == RideStatus::DRIVER_ARRIVING) {
        onReachedPickup(*r, trace);
    } else if (type == EventType::REACHED_DROP && r->status == RideStatus::ON_TRIP) {
        onReachedDrop(*r, trace);
    }
}

void RideSystem::schedule(EventType type, Ride& r, double time, int extra, int version, DSTrace& trace) {
    HeapItem e = makeHeapItem(time, nextSeq, r.id);
    nextSeq++;
    e.type = (int)type;
    e.version = version;
    e.extra = extra;
    eventHeap.push(e);
    trace.add("MinHeap", "push", "O(log n)",
              eventTypeName(type) + " for ride #" + to_string(r.id) + " in " + DSTrace::num(time - clock, 0) + " s");
}

double RideSystem::legSeconds(int roadId) const {
    return cityMap.graph().effectiveWeight(roadId) / CAR_SPEED_KMH * 3600.0 / config.demoSpeed;
}

void RideSystem::startMotion(Driver& d, const PathResult& path) {
    d.motion.clear();
    d.reachedTarget = false;
    if (path.nodeCount < 2) return;
    double t = clock;
    for (int i = 0; i < path.nodeCount; i++) d.motion.nodes[i] = path.nodes[i];
    for (int i = 0; i < path.nodeCount - 1; i++) {
        d.motion.roads[i] = path.roads[i];
        d.motion.legStart[i] = t;
        t += legSeconds(path.roads[i]);
        d.motion.legEnd[i] = t;
    }
    d.motion.legCount = path.nodeCount - 1;
}

// the end of the current road that the car is closer to
int RideSystem::nearestNode(const Driver& d) const {
    if (!d.motion.active()) return d.areaId;
    if (clock >= d.motion.endTime()) return d.motion.nodes[d.motion.legCount];
    int i = d.motion.legAt(clock);
    double span = d.motion.legEnd[i] - d.motion.legStart[i];
    double progress = span > 0 ? (clock - d.motion.legStart[i]) / span : 1.0;
    return progress < 0.5 ? d.motion.nodes[i] : d.motion.nodes[i + 1];
}

DriverPosition RideSystem::positionOf(const Driver& d) const {
    const Graph& g = cityMap.graph();
    DriverPosition pos;
    if (!d.motion.active()) {
        pos.lat = g.getNode(d.areaId).lat;
        pos.lng = g.getNode(d.areaId).lng;
        return pos;
    }
    int i = d.motion.legAt(clock);
    double span = d.motion.legEnd[i] - d.motion.legStart[i];
    double p = span > 0 ? (clock - d.motion.legStart[i]) / span : 1.0;
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    const Area& a = g.getNode(d.motion.nodes[i]);
    const Area& b = g.getNode(d.motion.nodes[i + 1]);
    pos.lat = a.lat + (b.lat - a.lat) * p;
    pos.lng = a.lng + (b.lng - a.lng) * p;
    return pos;
}

double RideSystem::etaSeconds(const Driver& d) const {
    if (!d.motion.active() || d.motion.endTime() <= clock) return 0;
    return d.motion.endTime() - clock;
}

void RideSystem::setTrip(Ride& r, const PathResult& trip) {
    for (int i = 0; i < trip.nodeCount; i++) r.tripNodes[i] = trip.nodes[i];
    r.tripCount = trip.nodeCount;
}

void RideSystem::recomputeSurge() {
    int demand[MAX_NODES];
    int freeAt[MAX_NODES];
    for (int a = 0; a < cityMap.areaCount(); a++) {
        demand[a] = pendingPerArea.get(a);
        freeAt[a] = 0;
    }
    for (int i = 0; i < users.driverCount(); i++) {
        Driver* d = users.driverAt(i);
        if (d->status == DriverStatus::AVAILABLE) freeAt[d->areaId]++;
    }
    surgeEngine.recompute(cityMap.graph(), demand, freeAt);
}

void RideSystem::saveRides() {
    json list = json::array();
    for (int i = 0; i < numRides; i++) {
        Ride* r = rides[i];
        json trip = json::array();
        for (int k = 0; k < r->tripCount; k++) trip.push_back(r->tripNodes[k]);
        json bids = json::array();
        for (int k = 0; k < r->bidCount; k++) {
            json b;
            b["driverId"] = r->bids[k].driverId;
            b["price"] = r->bids[k].price;
            b["pickupKm"] = r->bids[k].pickupKm;
            bids.push_back(b);
        }
        json row;
        row["id"] = r->id;
        row["riderId"] = r->riderId;
        row["driverId"] = r->driverId;
        row["pickup"] = r->pickup;
        row["drop"] = r->drop;
        row["type"] = rideTypeName(r->type);
        row["status"] = rideStatusName(r->status);
        row["distanceKm"] = r->distanceKm;
        row["surge"] = r->surge;
        row["estimatedFare"] = r->estimatedFare;
        row["offerFare"] = r->offerFare;
        row["fare"] = r->fare;
        row["createdAt"] = r->createdAt;
        row["finishedAt"] = r->finishedAt;
        row["waitSeconds"] = r->waitSeconds;
        row["cancelReason"] = r->cancelReason;
        row["cancelledBy"] = roleName(r->cancelledBy);
        row["rating"] = r->rating;
        row["riderRating"] = r->riderRating;
        row["tripNodes"] = trip;
        row["bids"] = bids;
        list.push_back(row);
    }
    Storage::writeJson(dataFolder + "rides.json", list);
}

int readIntField(const json& row, string key, int fallback) {
    if (row.contains(key) && row[key].is_number_integer()) return row[key].get<int>();
    return fallback;
}

double readDoubleField(const json& row, string key, double fallback) {
    if (row.contains(key) && row[key].is_number()) return row[key].get<double>();
    return fallback;
}

// rides that were still running when the server stopped are cancelled
void RideSystem::loadRides(string& log) {
    string warning;
    json list = Storage::readArray(dataFolder + "rides.json", warning);
    if (!warning.empty()) log += warning + "\n";
    bool changed = false;
    for (int i = 0; i < (int)list.size(); i++) {
        json row = list[i];
        string intFields[5] = {"id", "riderId", "driverId", "pickup", "drop"};
        bool ok = row.is_object();
        for (int f = 0; f < 5 && ok; f++) {
            if (!row.contains(intFields[f]) || !row[intFields[f]].is_number_integer()) ok = false;
        }
        RideType type = RideType::MINI;
        RideStatus status = RideStatus::CANCELLED;
        if (ok && (!row.contains("type") || !row["type"].is_string() || !parseRideType(row["type"].get<string>(), type))) ok = false;
        if (ok && (!row.contains("status") || !row["status"].is_string() || !parseRideStatus(row["status"].get<string>(), status))) {
            ok = false;
        }
        if (ok && (!cityMap.isValidArea(row["pickup"].get<int>()) || !cityMap.isValidArea(row["drop"].get<int>()))) ok = false;
        if (!ok) {
            log += "rides.json: skipped record " + to_string(i) + " (missing or bad fields)\n";
            continue;
        }
        int id = row["id"].get<int>();
        if (rideIndex.contains(id)) {
            log += "rides.json: skipped record " + to_string(i) + " (duplicate id)\n";
            continue;
        }
        Ride* r = new Ride;
        r->id = id;
        r->riderId = row["riderId"].get<int>();
        r->driverId = row["driverId"].get<int>();
        if (users.findDriver(r->driverId) == NULL) r->driverId = -1;
        r->pickup = row["pickup"].get<int>();
        r->drop = row["drop"].get<int>();
        r->type = type;
        r->status = status;
        r->distanceKm = readDoubleField(row, "distanceKm", 0);
        r->surge = readDoubleField(row, "surge", 1.0);
        r->fare = readIntField(row, "fare", 0);
        r->estimatedFare = readIntField(row, "estimatedFare", r->fare);
        r->offerFare = readIntField(row, "offerFare", r->fare);
        r->createdAt = row.contains("createdAt") && row["createdAt"].is_number_integer() ? row["createdAt"].get<long long>() : 0;
        r->finishedAt = row.contains("finishedAt") && row["finishedAt"].is_number_integer() ? row["finishedAt"].get<long long>() : 0;
        r->waitSeconds = readDoubleField(row, "waitSeconds", -1);
        r->cancelReason = row.contains("cancelReason") && row["cancelReason"].is_string() ? row["cancelReason"].get<string>() : "";
        r->cancelledBy = Role::NONE;
        if (row.contains("cancelledBy") && row["cancelledBy"].is_string()) parseRole(row["cancelledBy"].get<string>(), r->cancelledBy);
        r->rating = readIntField(row, "rating", 0);
        r->riderRating = readIntField(row, "riderRating", 0);
        r->tripCount = 0;
        if (row.contains("tripNodes") && row["tripNodes"].is_array()) {
            json trip = row["tripNodes"];
            for (int k = 0; k < (int)trip.size() && k < MAX_ROUTE; k++) {
                if (trip[k].is_number_integer() && cityMap.isValidArea(trip[k].get<int>())) {
                    r->tripNodes[r->tripCount] = trip[k].get<int>();
                    r->tripCount++;
                }
            }
        }
        r->bidCount = 0;
        if (row.contains("bids") && row["bids"].is_array()) {
            json bids = row["bids"];
            for (int k = 0; k < (int)bids.size() && r->bidCount < MAX_NEARBY; k++) {
                if (!bids[k].is_object()) continue;
                Bid& b = r->bids[r->bidCount];
                b.driverId = readIntField(bids[k], "driverId", -1);
                b.price = readIntField(bids[k], "price", 0);
                b.pickupKm = readDoubleField(bids[k], "pickupKm", 0);
                b.etaMinutes = b.pickupKm / CAR_SPEED_KMH * 60.0;
                b.expiresAt = 0;
                b.version = 0;
                b.active = false;
                r->bidCount++;
            }
        }
        r->requestTime = 0;
        r->expiresAt = 0;
        r->eventVersion = 0;
        r->nearbyCount = 0;
        r->bidHeap = NULL;
        r->pickupDist = NULL;
        r->inQueue = false;
        r->demoPickScheduled = false;
        if (!isFinished(r->status)) {
            r->status = RideStatus::CANCELLED;
            r->cancelReason = "Server restarted";
            r->cancelledBy = Role::NONE;
            r->finishedAt = epochSeconds();
            changed = true;
        }
        addRide(r);
        Rider* rider = users.findRider(r->riderId);
        if (rider != NULL) rider->history.pushFront(r->id);
        Driver* d = users.findDriver(r->driverId);
        if (d != NULL) d->history.pushFront(r->id);
    }
    if (changed) saveRides();
}

Ride* RideSystem::findRide(int id) const {
    int slot = -1;
    if (!rideIndex.find(id, slot)) return NULL;
    return rides[slot];
}

int RideSystem::rideCount() const {
    return numRides;
}

Ride* RideSystem::rideAt(int i) const {
    return rides[i];
}

double RideSystem::now() const {
    return clock;
}

int RideSystem::getDemoSpeed() const {
    return config.demoSpeed;
}

const Settings& RideSystem::settings() const {
    return config;
}

OpResult RideSystem::setSettings(const Settings& s) {
    if (s.minFarePercent < 50 || s.minFarePercent > 100) return errorResult(400, "INVALID_SETTING", "Minimum fare must be 50 to 100 percent");
    if (s.searchRadiusKm < 1 || s.searchRadiusKm > 50) return errorResult(400, "INVALID_SETTING", "Search radius must be 1 to 50 km");
    if (s.requestTimeoutSeconds < 30 || s.requestTimeoutSeconds > 600) {
        return errorResult(400, "INVALID_SETTING", "Request timeout must be 30 to 600 seconds");
    }
    if (s.bidTimeoutSeconds < 10 || s.bidTimeoutSeconds > 120) return errorResult(400, "INVALID_SETTING", "Bid timeout must be 10 to 120 seconds");
    if (s.maxFareMultiplier < 1 || s.maxFareMultiplier > 5) return errorResult(400, "INVALID_SETTING", "Maximum fare must be 1x to 5x the estimate");
    for (int t = 0; t < RIDE_TYPE_COUNT; t++) {
        if (s.baseFare[t] < 0 || s.baseFare[t] > 2000 || s.perKmFare[t] < 1 || s.perKmFare[t] > 500) {
            return errorResult(400, "INVALID_SETTING", "Fare rates must be positive and reasonable");
        }
    }
    if (s.demoSpeed < 1 || s.demoSpeed > 60) return errorResult(400, "INVALID_SETTING", "Demo speed must be 1 to 60");
    config = s;
    saveSettings();
    return okResult(0, "Settings saved");
}

void RideSystem::saveSettings() {
    json fares;
    for (int t = 0; t < RIDE_TYPE_COUNT; t++) {
        json f;
        f["base"] = config.baseFare[t];
        f["perKm"] = config.perKmFare[t];
        fares[rideTypeName((RideType)t)] = f;
    }
    json s;
    s["minFarePercent"] = config.minFarePercent;
    s["searchRadiusKm"] = config.searchRadiusKm;
    s["requestTimeoutSeconds"] = config.requestTimeoutSeconds;
    s["bidTimeoutSeconds"] = config.bidTimeoutSeconds;
    s["maxFareMultiplier"] = config.maxFareMultiplier;
    s["demoSpeed"] = config.demoSpeed;
    s["fares"] = fares;
    Storage::writeJson(dataFolder + "settings.json", s);
}

// missing values keep their defaults; values out of range are rejected as a whole
void RideSystem::loadSettings(string& log) {
    config = defaultSettings();
    string warning;
    json s = Storage::readObject(dataFolder + "settings.json", warning);
    if (!warning.empty()) log += warning + "\n";
    Settings loaded = config;
    if (s.contains("minFarePercent") && s["minFarePercent"].is_number_integer()) loaded.minFarePercent = s["minFarePercent"].get<int>();
    if (s.contains("searchRadiusKm") && s["searchRadiusKm"].is_number()) loaded.searchRadiusKm = s["searchRadiusKm"].get<double>();
    if (s.contains("requestTimeoutSeconds") && s["requestTimeoutSeconds"].is_number_integer()) {
        loaded.requestTimeoutSeconds = s["requestTimeoutSeconds"].get<int>();
    }
    if (s.contains("bidTimeoutSeconds") && s["bidTimeoutSeconds"].is_number_integer()) loaded.bidTimeoutSeconds = s["bidTimeoutSeconds"].get<int>();
    if (s.contains("maxFareMultiplier") && s["maxFareMultiplier"].is_number()) loaded.maxFareMultiplier = s["maxFareMultiplier"].get<double>();
    if (s.contains("demoSpeed") && s["demoSpeed"].is_number_integer()) loaded.demoSpeed = s["demoSpeed"].get<int>();
    if (s.contains("fares") && s["fares"].is_object()) {
        for (int t = 0; t < RIDE_TYPE_COUNT; t++) {
            string name = rideTypeName((RideType)t);
            if (!s["fares"].contains(name) || !s["fares"][name].is_object()) continue;
            json f = s["fares"][name];
            if (f.contains("base") && f["base"].is_number_integer()) loaded.baseFare[t] = f["base"].get<int>();
            if (f.contains("perKm") && f["perKm"].is_number_integer()) loaded.perKmFare[t] = f["perKm"].get<int>();
        }
    }
    if (!setSettings(loaded).ok) {
        log += "settings.json: a value is out of range, using the defaults\n";
        config = defaultSettings();
        saveSettings();
    }
}

// "Reset demo data": every ride is removed, accounts and roads stay
OpResult RideSystem::resetRides(DSTrace& trace) {
    int removed = numRides;
    clearRides();
    eventHeap.clear();
    users.resetRideStats();
    saveRides();
    recomputeSurge();
    trace.add("HashTable", "clear", "O(n)", to_string(removed) + " rides removed, accounts kept");
    return okResult(removed, to_string(removed) + " rides removed, accounts kept");
}

// one Dijkstra from the pickup, then free drivers within the radius go into a
// min-heap by distance and the nearest maxCount are popped
int RideSystem::findNearbyDrivers(int pickup, RideType type, bool anyType, double dist[], int ids[], double kms[],
                                  int maxCount, DSTrace* trace, StepLog* log) {
    Dijkstra::allDistances(cityMap.graph(), pickup, dist, trace);
    int n = users.driverCount();
    NearbyCandidate* cands = new NearbyCandidate[n + 1];
    for (int i = 0; i < n; i++) {
        Driver* d = users.driverAt(i);
        cands[i].driverId = d->id;
        cands[i].areaId = d->areaId;
        cands[i].free = d->status == DriverStatus::AVAILABLE;
        cands[i].rightType = anyType || d->type == type;
        if (log) log->setName(d->id, d->name);
    }
    int inRadius = 0;
    int found = pickNearest(dist, cands, n, config.searchRadiusKm, ids, kms, maxCount, inRadius, log);
    delete[] cands;
    if (trace) {
        trace->add("MinHeap", "nearbyDrivers", "O(D log D)",
                   to_string(inRadius) + " free drivers within " + DSTrace::num(config.searchRadiusKm, 0) + " km of " +
                       cityMap.areaName(pickup) + ", nearest " + to_string(found) + " picked");
    }
    return found;
}

bool RideSystem::setDemoSpeed(int speed) {
    if (speed < 1 || speed > 60) return false;
    config.demoSpeed = speed;
    saveSettings();
    return true;
}

Accounts& RideSystem::accounts() {
    return users;
}

const Accounts& RideSystem::accounts() const {
    return users;
}

CityMap& RideSystem::map() {
    return cityMap;
}

const CityMap& RideSystem::map() const {
    return cityMap;
}

const MinHeap& RideSystem::events() const {
    return eventHeap;
}

const SurgeEngine& RideSystem::surge() const {
    return surgeEngine;
}

const LinkedQueue& RideSystem::searchingQueue() const {
    return searching;
}

// every change bumps this number; open pages are told to refresh (server-sent events)
long long RideSystem::changeVersion() const {
    return version;
}

void RideSystem::touch() {
    version++;
}

int RideSystem::estimateFare(int pickup, int drop, RideType type, double& km, DSTrace* trace) {
    PathResult trip = Dijkstra::shortestPath(cityMap.graph(), pickup, drop, trace);
    if (!trip.found) return -1;
    km = trip.distance;
    return computeFare(config, type, trip.distance, surgeEngine.multiplierAt(pickup));
}

const LinkedList& RideSystem::activeRides() const {
    return active;
}

const HashTable& RideSystem::rideTable() const {
    return rideIndex;
}

TraceLog& RideSystem::log() {
    return traceLog;
}

TraceLog& RideSystem::activity() {
    return activityLog;
}

// plain sentences for the admin dashboard feed, kept in the same ring buffer type as the trace log
void RideSystem::recordActivity(string text) {
    DSTrace entry;
    entry.add("Activity", "", "", text);
    activityLog.addAll(entry, "");
}
