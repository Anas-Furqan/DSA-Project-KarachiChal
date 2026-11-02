#include "core/RideSystem.h"

using namespace std;

static string rideTag(int id) {
    return "ride #" + to_string(id);
}

OpResult RideSystem::requestRide(int riderId, int pickup, int drop, RideType type, int fare, DSTrace& trace) {
    Rider* rider = users.findRider(riderId);
    if (rider == NULL) return errorResult(404, "RIDER_NOT_FOUND", "Rider account not found");
    if (!cityMap.isValidArea(pickup)) return errorResult(400, "INVALID_AREA", "Unknown pickup area");
    if (!cityMap.isValidArea(drop)) return errorResult(400, "INVALID_AREA", "Unknown drop area");
    if (pickup == drop) return errorResult(400, "SAME_LOCATION", "Pickup and drop must be different areas");
    trace.add("HashTable", "find", "O(1) avg", rider->name + " has an active ride? " + (rider->activeRideId == -1 ? "no" : "yes"));
    if (rider->activeRideId != -1) {
        return errorResult(409, "ACTIVE_RIDE", "You already have an active ride (" + rideTag(rider->activeRideId) + ")");
    }
    PathResult trip = Dijkstra::shortestPath(cityMap.graph(), pickup, drop, &trace);
    if (!trip.found) return errorResult(409, "UNREACHABLE", "Destination unreachable due to road block");
    double surge = surgeEngine.multiplierAt(pickup);
    int estimate = computeFare(config, type, trip.distance, surge);
    if (fare < minimumFare(config, estimate)) {
        return errorResult(400, "BELOW_MIN_FARE", "Minimum fare is Rs " + to_string(minimumFare(config, estimate)));
    }
    if (fare > maximumFare(config, estimate)) {
        return errorResult(400, "ABOVE_MAX_FARE", "Maximum fare is Rs " + to_string(maximumFare(config, estimate)));
    }

    Ride* r = new Ride;
    r->id = nextRideId;
    r->riderId = riderId;
    r->driverId = -1;
    r->pickup = pickup;
    r->drop = drop;
    r->type = type;
    r->status = RideStatus::SEARCHING;
    r->distanceKm = trip.distance;
    r->surge = surge;
    r->estimatedFare = estimate;
    r->offerFare = fare;
    r->fare = fare;
    r->createdAt = epochSeconds();
    r->finishedAt = 0;
    r->requestTime = clock;
    r->expiresAt = clock + config.requestTimeoutSeconds;
    r->waitSeconds = -1;
    setTrip(*r, trip);
    r->cancelReason = "";
    r->cancelledBy = Role::NONE;
    r->rating = 0;
    r->riderRating = 0;
    r->eventVersion = 0;
    r->nearbyCount = 0;
    r->bidCount = 0;
    r->bidHeap = NULL;
    r->pickupDist = NULL;
    r->inQueue = false;
    r->demoPickScheduled = false;
    addRide(r);
    rider->activeRideId = r->id;
    active.pushFront(r->id);
    trace.add("HashTable", "insert", "O(1) avg", rideTag(r->id) + " stored, rider offers Rs " + to_string(fare));
    startSearch(*r, trace);
    saveRides();
    recordActivity(rider->name + " requested " + cityMap.areaName(pickup) + " → " + cityMap.areaName(drop) + " at Rs " +
                   to_string(fare));
    return okResult(r->id, "Looking for drivers near you");
}

// the request goes to the nearest free drivers; the distance table is kept so a
// driver who comes online later can be checked in O(1)
void RideSystem::startSearch(Ride& r, DSTrace& trace) {
    r.pickupDist = new double[MAX_NODES];
    r.bidHeap = new MinHeap;
    pendingPerArea.addTo(r.pickup, 1);
    int ids[MAX_NEARBY];
    double kms[MAX_NEARBY];
    int found = findNearbyDrivers(r.pickup, r.type, false, r.pickupDist, ids, kms, MAX_NEARBY, &trace);
    for (int i = 0; i < found; i++) {
        Driver* d = users.findDriver(ids[i]);
        if (d != NULL) sendRequestTo(r, *d, kms[i], trace);
    }
    r.eventVersion++;
    schedule(EventType::REQUEST_EXPIRE, r, r.expiresAt, 0, r.eventVersion, trace);
    searching.enqueue(r.id);
    r.inQueue = true;
    trace.add("LinkedQueue", "enqueue", "O(1)", rideTag(r.id) + " is searching (" + to_string(found) + " drivers nearby)");
}

void RideSystem::sendRequestTo(Ride& r, Driver& d, double km, DSTrace& trace) {
    r.nearby[r.nearbyCount] = d.id;
    r.nearbyKm[r.nearbyCount] = km;
    r.nearbyCount++;
    users.notify(d, "New ride request: " + cityMap.areaName(r.pickup) + " to " + cityMap.areaName(r.drop) + ", rider offers Rs " +
                        to_string(r.offerFare));
    trace.add("LinkedList", "pushFront", "O(1)", "Request sent to " + d.name + " (" + DSTrace::num(km, 1) + " km away)");
    if (d.isDemo) schedule(EventType::DEMO_BID, r, clock + DEMO_BID_SECONDS + rng() % 3, d.id, 0, trace);
}

// leaving SEARCHING: free the bid heap and the distance table
void RideSystem::closeSearch(Ride& r) {
    if (r.inQueue) {
        searching.removeById(r.id);
        r.inQueue = false;
    }
    if (r.pickupDist != NULL) pendingPerArea.addTo(r.pickup, -1);
    delete r.bidHeap;
    r.bidHeap = NULL;
    delete[] r.pickupDist;
    r.pickupDist = NULL;
    for (int i = 0; i < r.bidCount; i++) r.bids[i].active = false;
}

// a driver became free: he joins every open request of his type that is close enough
void RideSystem::addDriverToSearches(Driver& d, DSTrace& trace) {
    if (d.status != DriverStatus::AVAILABLE) return;
    for (QueueNode* q = searching.getFront(); q != NULL; q = q->next) {
        Ride* r = findRide(q->value);
        if (r == NULL || r->status != RideStatus::SEARCHING || r->type != d.type || r->pickupDist == NULL) continue;
        if (r->nearbyCount >= MAX_NEARBY || r->skipped.contains(d.id)) continue;
        bool already = false;
        for (int i = 0; i < r->nearbyCount; i++) {
            if (r->nearby[i] == d.id) already = true;
        }
        double km = r->pickupDist[d.areaId];
        if (already || km < 0 || km > config.searchRadiusKm) continue;
        sendRequestTo(*r, d, km, trace);
    }
}

Bid* RideSystem::bidOf(Ride& r, int driverId) {
    for (int i = 0; i < r.bidCount; i++) {
        if (r.bids[i].driverId == driverId) return &r.bids[i];
    }
    return NULL;
}

const Bid* RideSystem::findBid(const Ride& r, int driverId) const {
    for (int i = 0; i < r.bidCount; i++) {
        if (r.bids[i].driverId == driverId) return &r.bids[i];
    }
    return NULL;
}

double RideSystem::pickupKmFor(const Ride& r, int driverId) const {
    for (int i = 0; i < r.nearbyCount; i++) {
        if (r.nearby[i] == driverId) return r.nearbyKm[i];
    }
    return -1;
}

// a bid is only worth showing if it is fresh, not below the rider's price, and the driver is still free
bool RideSystem::bidIsValid(const Ride& r, const Bid& b) const {
    if (!b.active || clock >= b.expiresAt || b.price < r.offerFare) return false;
    Driver* d = users.findDriver(b.driverId);
    return d != NULL && d->status == DriverStatus::AVAILABLE;
}

// pops a copy of the bid heap, so bids come out cheapest first (then lowest ETA);
// old versions and bids that are no longer valid are skipped (lazy deletion)
int RideSystem::sortedBids(const Ride& r, Bid out[], int maxCount) const {
    if (r.bidHeap == NULL) return 0;
    MinHeap copy;
    for (int i = 0; i < r.bidHeap->size(); i++) copy.push(r.bidHeap->itemAt(i));
    int count = 0;
    HeapItem item;
    while (count < maxCount && copy.popMin(item)) {
        const Bid* b = findBid(r, item.value);
        if (b == NULL || b->version != item.version || !bidIsValid(r, *b)) continue;
        out[count] = *b;
        count++;
    }
    return count;
}

int RideSystem::requestsFor(const Driver& d, int rideIds[], int maxCount) const {
    if (d.status != DriverStatus::AVAILABLE) return 0;
    int count = 0;
    for (QueueNode* q = searching.getFront(); q != NULL && count < maxCount; q = q->next) {
        Ride* r = findRide(q->value);
        if (r == NULL || r->status != RideStatus::SEARCHING || r->skipped.contains(d.id)) continue;
        if (pickupKmFor(*r, d.id) < 0) continue;
        rideIds[count] = r->id;
        count++;
    }
    return count;
}

OpResult RideSystem::placeBid(int driverId, int rideId, int price, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    if (d->status != DriverStatus::AVAILABLE) return errorResult(409, "NOT_AVAILABLE", "Go online (and finish your trip) to send offers");
    Ride* r = findRide(rideId);
    if (r == NULL) return errorResult(404, "RIDE_NOT_FOUND", "This request no longer exists");
    if (r->status != RideStatus::SEARCHING) {
        if (isFinished(r->status)) return errorResult(409, "REQUEST_CLOSED", "This request is no longer open");
        return errorResult(409, "RIDE_TAKEN", "Ride taken by another driver");
    }
    double km = pickupKmFor(*r, d->id);
    if (km < 0 || r->skipped.contains(d->id)) return errorResult(403, "NOT_NEARBY", "This request was not sent to you");
    if (price < r->offerFare) {
        return errorResult(400, "BID_TOO_LOW", "You can't offer less than the rider's Rs " + to_string(r->offerFare));
    }
    int maxFare = maximumFare(config, r->estimatedFare);
    if (price > maxFare) return errorResult(400, "BID_TOO_HIGH", "Maximum fare is Rs " + to_string(maxFare));

    Bid* b = bidOf(*r, d->id);
    if (b == NULL) {
        b = &r->bids[r->bidCount];
        r->bidCount++;
        b->driverId = d->id;
        b->version = 0;
    }
    b->price = price;
    b->pickupKm = km;
    b->etaMinutes = km / CAR_SPEED_KMH * 60.0;
    b->expiresAt = clock + config.bidTimeoutSeconds;
    b->version++;
    b->active = true;
    HeapItem item = makeHeapItem(price, (long long)(b->etaMinutes * 100), d->id);
    item.version = b->version;
    r->bidHeap->push(item);
    trace.add("MinHeap", "push", "O(log n)", d->name + " offers Rs " + to_string(price) + " for " + rideTag(r->id) +
                                                 (b->version > 1 ? " (updated, old bid is now stale)" : ""));
    schedule(EventType::BID_EXPIRE, *r, b->expiresAt, d->id, b->version, trace);
    Rider* rider = users.findRider(r->riderId);
    if (rider != NULL && rider->isDemo && !r->demoPickScheduled) {
        r->demoPickScheduled = true;
        schedule(EventType::DEMO_PICK, *r, clock + DEMO_PICK_SECONDS, 0, r->eventVersion, trace);
    }
    saveRides();
    return okResult(r->id, price == r->offerFare ? "Accepted at the rider's price" : "Your offer of Rs " + to_string(price) + " was sent");
}

OpResult RideSystem::skipRequest(int driverId, int rideId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    Ride* r = findRide(rideId);
    if (r == NULL || r->status != RideStatus::SEARCHING) return errorResult(409, "REQUEST_CLOSED", "This request is no longer open");
    if (pickupKmFor(*r, d->id) < 0) return errorResult(403, "NOT_NEARBY", "This request was not sent to you");
    if (!r->skipped.contains(d->id)) r->skipped.pushFront(d->id);
    Bid* b = bidOf(*r, d->id);
    if (b != NULL) b->active = false;
    trace.add("LinkedList", "pushFront", "O(1)", d->name + " skipped " + rideTag(r->id));
    return okResult(r->id, "Request hidden");
}

OpResult RideSystem::raiseFare(int riderId, int fare, DSTrace& trace) {
    Rider* rider = users.findRider(riderId);
    if (rider == NULL) return errorResult(404, "RIDER_NOT_FOUND", "Rider account not found");
    Ride* r = findRide(rider->activeRideId);
    if (r == NULL || r->status != RideStatus::SEARCHING) return errorResult(409, "NOT_SEARCHING", "You have no open request");
    if (fare <= r->offerFare) return errorResult(400, "FARE_NOT_HIGHER", "The new fare must be higher than Rs " + to_string(r->offerFare));
    int maxFare = maximumFare(config, r->estimatedFare);
    if (fare > maxFare) return errorResult(400, "ABOVE_MAX_FARE", "Maximum fare is Rs " + to_string(maxFare));
    r->offerFare = fare;
    r->fare = fare;
    for (int i = 0; i < r->bidCount; i++) {
        if (r->bids[i].active && r->bids[i].price < fare) r->bids[i].active = false;
    }
    for (int i = 0; i < r->nearbyCount; i++) {
        Driver* d = users.findDriver(r->nearby[i]);
        if (d != NULL) users.notify(*d, "Rider raised the fare for " + rideTag(r->id) + " to Rs " + to_string(fare));
    }
    trace.add("HashTable", "find", "O(1) avg", rideTag(r->id) + " fare raised to Rs " + to_string(fare) + ", lower bids dropped");
    saveRides();
    return okResult(r->id, "Fare raised to Rs " + to_string(fare));
}

OpResult RideSystem::acceptBid(int riderId, int driverId, DSTrace& trace) {
    Rider* rider = users.findRider(riderId);
    if (rider == NULL) return errorResult(404, "RIDER_NOT_FOUND", "Rider account not found");
    Ride* r = findRide(rider->activeRideId);
    if (r == NULL || r->status != RideStatus::SEARCHING) return errorResult(409, "NOT_SEARCHING", "You have no open request");
    Bid* b = bidOf(*r, driverId);
    if (b == NULL || !b->active || clock >= b->expiresAt || b->price < r->offerFare) {
        return errorResult(409, "BID_EXPIRED", "This offer has expired");
    }
    Driver* d = users.findDriver(driverId);
    if (d == NULL || d->status != DriverStatus::AVAILABLE) {
        b->active = false;
        trace.add("MinHeap", "lazyDelete", "O(1)", "Driver #" + to_string(driverId) + " is no longer free, bid dropped");
        return errorResult(409, "DRIVER_UNAVAILABLE", "This driver is no longer available");
    }
    closeSearch(*r);
    r->status = RideStatus::ACCEPTED;
    r->driverId = d->id;
    r->fare = b->price;
    r->eventVersion++;
    trace.add("MinHeap", "popMin", "O(log n)", rider->name + " accepted " + d->name + " at Rs " + to_string(r->fare));
    for (int i = 0; i < r->nearbyCount; i++) {
        Driver* other = users.findDriver(r->nearby[i]);
        if (other != NULL && other->id != d->id) users.notify(*other, rideTag(r->id) + ": ride taken by another driver");
    }
    users.notify(*d, "Your offer for " + rideTag(r->id) + " was accepted, drive to " + cityMap.areaName(r->pickup));
    recordActivity(rider->name + " accepted " + d->name + " at Rs " + to_string(r->fare) + " (" + rideTag(r->id) + ")");
    d->status = DriverStatus::TO_PICKUP;
    d->rideId = r->id;
    PathResult toPickup = Dijkstra::shortestPath(cityMap.graph(), d->areaId, r->pickup, &trace);
    startMotion(*d, toPickup);
    r->status = RideStatus::DRIVER_ARRIVING;
    saveRides();
    if (d->motion.active()) {
        schedule(EventType::REACHED_PICKUP, *r, d->motion.endTime(), 0, r->eventVersion, trace);
    } else {
        onReachedPickup(*r, trace);
    }
    return okResult(r->id, d->name + " is on the way");
}

void RideSystem::onRequestExpired(Ride& r, DSTrace& trace) {
    for (int i = 0; i < r.nearbyCount; i++) {
        Driver* d = users.findDriver(r.nearby[i]);
        if (d != NULL) users.notify(*d, rideTag(r.id) + " expired");
    }
    closeSearch(r);
    finishRide(r, RideStatus::EXPIRED, "No driver accepted in time", Role::NONE, trace);
    recordActivity(rideTag(r.id) + " expired with no accepted bid");
}

void RideSystem::onDemoBid(Ride& r, int driverId, DSTrace& trace) {
    Driver* d = users.findDriver(driverId);
    if (d == NULL || d->status != DriverStatus::AVAILABLE || bidOf(r, driverId) != NULL) return;
    int price = r.offerFare;
    if (rng() % 2 == 0) price += 20;
    if (price > maximumFare(config, r.estimatedFare)) price = r.offerFare;
    placeBid(driverId, r.id, price, trace);
}

// a demo rider takes the cheapest valid bid, or waits a little more
void RideSystem::onDemoPick(Ride& r, DSTrace& trace) {
    Bid best[1];
    if (sortedBids(r, best, 1) == 0) {
        schedule(EventType::DEMO_PICK, r, clock + DEMO_PICK_SECONDS, 0, r.eventVersion, trace);
        return;
    }
    if (!acceptBid(r.riderId, best[0].driverId, trace).ok) {
        schedule(EventType::DEMO_PICK, r, clock + DEMO_PICK_SECONDS, 0, r.eventVersion, trace);
    }
}

OpResult RideSystem::goOnline(int driverId, int area, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    if (d->status == DriverStatus::PENDING) return errorResult(403, "NOT_APPROVED", "Your account is waiting for admin approval");
    if (d->status == DriverStatus::REJECTED) return errorResult(403, "REJECTED", "Your registration was rejected");
    if (d->status == DriverStatus::SUSPENDED) return errorResult(403, "SUSPENDED", "Your account is suspended by the admin");
    if (!cityMap.isValidArea(area)) return errorResult(400, "INVALID_AREA", "Unknown area");
    if (d->status != DriverStatus::OFFLINE && d->status != DriverStatus::AVAILABLE) {
        return errorResult(409, "ON_RIDE", "Finish your current ride first");
    }
    d->status = DriverStatus::AVAILABLE;
    d->areaId = area;
    d->motion.clear();
    trace.add("HashTable", "find", "O(1) avg", d->name + " is online at " + cityMap.areaName(area));
    addDriverToSearches(*d, trace);
    return okResult(d->id, "You are online");
}

OpResult RideSystem::goOffline(int driverId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    if (d->status == DriverStatus::PENDING) return errorResult(403, "NOT_APPROVED", "Your account is waiting for admin approval");
    if (d->status == DriverStatus::REJECTED) return errorResult(403, "REJECTED", "Your registration was rejected");
    if (d->status == DriverStatus::TO_PICKUP || d->status == DriverStatus::AT_PICKUP || d->status == DriverStatus::ON_TRIP) {
        return errorResult(409, "ON_RIDE", "You cannot go offline during a ride");
    }
    if (d->status == DriverStatus::SUSPENDED) return okResult(d->id, "You are offline");
    d->status = DriverStatus::OFFLINE;
    trace.add("HashTable", "find", "O(1) avg", d->name + " is offline, his open bids are skipped from now on");
    return okResult(d->id, "You are offline");
}
