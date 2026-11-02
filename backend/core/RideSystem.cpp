#include "core/RideSystem.h"
#include <chrono>

#include "core/Storage.h"

using namespace std;

RideSystem::RideSystem() {
    dataFolder = "data/";
    clock = 0;
    nextSeq = 0;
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
        delete rides[i]->candidates;
        delete rides[i];
    }
    numRides = 0;
    nextRideId = 1001;
    rideIndex.clear();
    pendingPerArea.clear();
    active.clear();
    waiting.clear();
}

bool RideSystem::init(string mapFile, string folder, string& error, string& log) {
    if (!cityMap.loadFromFile(mapFile, error)) return false;
    dataFolder = folder;
    surgeEngine.reset(cityMap.areaCount());
    roadUndo.clear();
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
    if (trace.size() > 0) traceLog.addAll(trace, "clock");
}

// every event carries the ride's version; if the ride changed since, the event is stale
void RideSystem::handleEvent(const HeapItem& e, DSTrace& trace) {
    EventType type = (EventType)e.type;
    Ride* r = findRide(e.value);
    if (r == NULL || r->eventVersion != e.version) {
        trace.add("MinHeap", "popMin", "O(log n)", "Stale " + eventTypeName(type) + " for ride #" + to_string(e.value) + " ignored");
        return;
    }
    trace.add("MinHeap", "popMin", "O(log n)", eventTypeName(type) + " for ride #" + to_string(r->id));
    if (type == EventType::OFFER_TIMEOUT && r->status == RideStatus::WAITING && r->offerDriverId != -1) {
        Driver* d = users.findDriver(r->offerDriverId);
        if (d != NULL) {
            users.notify(*d, "Offer for ride #" + to_string(r->id) + " expired");
            d->status = DriverStatus::AVAILABLE;
            d->rideId = -1;
            r->declined.pushFront(d->id);
        }
        r->offerDriverId = -1;
        r->eventVersion++;
        offerNext(*r, trace);
    } else if (type == EventType::DEMO_ACCEPT && r->offerDriverId != -1) {
        acceptOffer(r->offerDriverId, trace);
    } else if (type == EventType::REACHED_PICKUP && r->status == RideStatus::ASSIGNED) {
        onReachedPickup(*r, trace);
    } else if (type == EventType::REACHED_DROP && r->status == RideStatus::IN_PROGRESS) {
        onReachedDrop(*r, trace);
    }
}

void RideSystem::schedule(EventType type, Ride& r, double time, DSTrace& trace) {
    HeapItem e = makeHeapItem(time, nextSeq, r.id);
    nextSeq++;
    e.type = (int)type;
    e.version = r.eventVersion;
    eventHeap.push(e);
    trace.add("MinHeap", "push", "O(log n)",
              eventTypeName(type) + " for ride #" + to_string(r.id) + " in " + DSTrace::num(time - clock, 0) + " s");
}

// the admin demo speed makes cars drive faster than real life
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
        row["fare"] = r->fare;
        row["createdAt"] = r->createdAt;
        row["finishedAt"] = r->finishedAt;
        row["waitSeconds"] = r->waitSeconds;
        row["cancelReason"] = r->cancelReason;
        row["rating"] = r->rating;
        row["tripNodes"] = trip;
        list.push_back(row);
    }
    Storage::writeArray(dataFolder + "rides.json", list);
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
        if (ok && users.findRider(row["riderId"].get<int>()) == NULL) ok = false;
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
        r->distanceKm = row.contains("distanceKm") && row["distanceKm"].is_number() ? row["distanceKm"].get<double>() : 0;
        r->surge = row.contains("surge") && row["surge"].is_number() ? row["surge"].get<double>() : 1.0;
        r->fare = row.contains("fare") && row["fare"].is_number_integer() ? row["fare"].get<int>() : 0;
        r->createdAt = row.contains("createdAt") && row["createdAt"].is_number_integer() ? row["createdAt"].get<long long>() : 0;
        r->finishedAt = row.contains("finishedAt") && row["finishedAt"].is_number_integer() ? row["finishedAt"].get<long long>() : 0;
        r->waitSeconds = row.contains("waitSeconds") && row["waitSeconds"].is_number() ? row["waitSeconds"].get<double>() : -1;
        r->cancelReason = row.contains("cancelReason") && row["cancelReason"].is_string() ? row["cancelReason"].get<string>() : "";
        r->rating = row.contains("rating") && row["rating"].is_number_integer() ? row["rating"].get<int>() : 0;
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
        r->requestTime = 0;
        r->eventVersion = 0;
        r->offerDriverId = -1;
        r->offerExpires = 0;
        r->offersMade = 0;
        r->inQueue = false;
        r->candidates = NULL;
        if (r->status != RideStatus::COMPLETED && r->status != RideStatus::CANCELLED) {
            r->status = RideStatus::CANCELLED;
            r->cancelReason = "Server restarted";
            r->finishedAt = epochSeconds();
            changed = true;
        }
        addRide(r);
        users.findRider(r->riderId)->history.pushFront(r->id);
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

// one Dijkstra from the pickup, then free drivers within the radius go into a
// min-heap by distance and the nearest maxCount are popped
int RideSystem::findNearbyDrivers(int pickup, RideType type, bool anyType, double dist[], int ids[], double kms[],
                                  int maxCount, DSTrace* trace) {
    Dijkstra::allDistances(cityMap.graph(), pickup, dist, trace);
    MinHeap nearest;
    for (int i = 0; i < users.driverCount(); i++) {
        Driver* d = users.driverAt(i);
        if (d->status != DriverStatus::AVAILABLE || (!anyType && d->type != type)) continue;
        double km = dist[d->areaId];
        if (km < 0 || km > config.searchRadiusKm) continue;
        nearest.push(makeHeapItem(km, d->id, d->id));
    }
    int found = 0;
    HeapItem item;
    while (found < maxCount && nearest.popMin(item)) {
        ids[found] = item.value;
        kms[found] = item.key;
        found++;
    }
    if (trace) {
        trace->add("MinHeap", "nearbyDrivers", "O(D log D)",
                   to_string(nearest.size() + found) + " free drivers within " + DSTrace::num(config.searchRadiusKm, 0) +
                       " km of " + cityMap.areaName(pickup) + ", nearest " + to_string(found) + " picked");
    }
    return found;
}

bool RideSystem::setDemoSpeed(int speed) {
    if (speed < 1 || speed > 60) return false;
    config.demoSpeed = speed;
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

const LinkedQueue& RideSystem::waitingQueue() const {
    return waiting;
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
