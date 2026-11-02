#include "core/RideSystem.h"

using namespace std;

static string rideTag(int id) {
    return "ride #" + to_string(id);
}

Driver* RideSystem::driverOrError(int driverId, OpResult& error) {
    Driver* d = users.findDriver(driverId);
    if (d == NULL) error = errorResult(404, "DRIVER_NOT_FOUND", "Driver account not found");
    return d;
}

OpResult RideSystem::book(int riderId, int pickup, int drop, RideType type, DSTrace& trace) {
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

    Ride* r = new Ride;
    r->id = nextRideId;
    r->riderId = riderId;
    r->driverId = -1;
    r->pickup = pickup;
    r->drop = drop;
    r->type = type;
    r->status = RideStatus::WAITING;
    r->distanceKm = trip.distance;
    r->surge = surgeEngine.multiplierAt(pickup);
    r->fare = computeFare(config, type, trip.distance, r->surge);
    r->createdAt = epochSeconds();
    r->finishedAt = 0;
    r->requestTime = clock;
    r->waitSeconds = -1;
    setTrip(*r, trip);
    r->cancelReason = "";
    r->rating = 0;
    r->eventVersion = 0;
    r->offerDriverId = -1;
    r->offerExpires = 0;
    r->offersMade = 0;
    r->inQueue = false;
    r->candidates = NULL;
    addRide(r);
    rider->activeRideId = r->id;
    active.pushFront(r->id);
    pendingPerArea.addTo(pickup, 1);
    trace.add("HashTable", "insert", "O(1) avg", rideTag(r->id) + " stored, fare Rs " + to_string(r->fare));
    startOffers(*r, trace);
    saveRides();
    return okResult(r->id, "Looking for a driver");
}

// One Dijkstra from the pickup gives the distance to every area. Every free driver
// of the right type goes into a min-heap by that distance, so a reject or timeout
// only needs popMin for the next driver, not a new search.
void RideSystem::startOffers(Ride& r, DSTrace& trace) {
    clearCandidates(r);
    double dist[MAX_NODES];
    Dijkstra::allDistances(cityMap.graph(), r.pickup, dist, &trace);
    r.candidates = new MinHeap;
    for (int i = 0; i < users.driverCount(); i++) {
        Driver* d = users.driverAt(i);
        if (d->status != DriverStatus::AVAILABLE || d->type != r.type || dist[d->areaId] < 0) continue;
        if (r.declined.contains(d->id)) continue;
        r.candidates->push(makeHeapItem(dist[d->areaId], d->id, d->id));
        trace.add("MinHeap", "push", "O(log n)", "Candidate " + d->name + " at " + DSTrace::num(dist[d->areaId], 1) + " km");
    }
    offerNext(r, trace);
}

// a candidate may have gone offline or taken another ride since the heap was
// built, so he is skipped when popped (lazy deletion, like stale entries in Dijkstra)
bool RideSystem::offerNext(Ride& r, DSTrace& trace) {
    HeapItem c;
    while (r.candidates != NULL && r.candidates->popMin(c)) {
        Driver* d = users.findDriver(c.value);
        if (d == NULL || d->status != DriverStatus::AVAILABLE || r.declined.contains(d->id)) {
            string name = d != NULL ? d->name : "driver #" + to_string(c.value);
            trace.add("MinHeap", "popMin", "O(log n)", "Skipped " + name + " (no longer available)");
            continue;
        }
        trace.add("MinHeap", "popMin", "O(log n)", "Nearest candidate " + d->name + " (" + DSTrace::num(c.key, 1) + " km)");
        d->status = DriverStatus::OFFERED;
        d->rideId = r.id;
        r.offerDriverId = d->id;
        r.offerExpires = clock + OFFER_SECONDS;
        r.offersMade++;
        r.eventVersion++;
        schedule(EventType::OFFER_TIMEOUT, r, r.offerExpires, trace);
        if (d->isDemo) schedule(EventType::DEMO_ACCEPT, r, clock + DEMO_ACCEPT_SECONDS, trace);
        users.notify(*d, "New ride offer: " + cityMap.areaName(r.pickup) + " to " + cityMap.areaName(r.drop) + ", Rs " +
                             to_string(r.fare));
        return true;
    }
    clearCandidates(r);
    r.offerDriverId = -1;
    if (!r.inQueue) {
        waiting.enqueue(r.id);
        r.inQueue = true;
        trace.add("LinkedQueue", "enqueue", "O(1)",
                  "No free " + rideTypeName(r.type) + " driver, " + rideTag(r.id) + " waits (position " + to_string(waiting.size()) + ")");
    }
    return false;
}

void RideSystem::clearCandidates(Ride& r) {
    delete r.candidates;
    r.candidates = NULL;
}

// a driver became free: give him the first waiting ride he can take
void RideSystem::serveWaitingQueue(DSTrace& trace) {
    int count = waiting.size();
    if (count == 0) return;
    int* ids = new int[count];
    int k = 0;
    for (QueueNode* q = waiting.getFront(); q != NULL; q = q->next) {
        ids[k] = q->value;
        k++;
    }
    for (int i = 0; i < count; i++) {
        Ride* r = findRide(ids[i]);
        if (r == NULL || r->status != RideStatus::WAITING || r->offerDriverId != -1) continue;
        startOffers(*r, trace);
        if (r->offerDriverId != -1) {
            int front = 0;
            if (i == 0 && waiting.dequeue(front)) {
                trace.add("LinkedQueue", "dequeue", "O(1)", rideTag(front) + " left the waiting queue");
            } else {
                waiting.removeById(r->id);
                trace.add("LinkedQueue", "removeById", "O(n)", rideTag(r->id) + " left the waiting queue");
            }
            r->inQueue = false;
            break;
        }
    }
    delete[] ids;
}

OpResult RideSystem::acceptOffer(int driverId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    if (d->status != DriverStatus::OFFERED) return errorResult(409, "NO_OFFER", "No active offer (it may have expired)");
    Ride* r = findRide(d->rideId);
    if (r == NULL || r->status != RideStatus::WAITING || r->offerDriverId != d->id) {
        return errorResult(409, "OFFER_EXPIRED", "This offer is no longer valid");
    }
    r->status = RideStatus::ASSIGNED;
    r->driverId = d->id;
    r->offerDriverId = -1;
    r->eventVersion++;
    clearCandidates(*r);
    if (r->inQueue) {
        waiting.removeById(r->id);
        r->inQueue = false;
    }
    pendingPerArea.addTo(r->pickup, -1);
    d->status = DriverStatus::TO_PICKUP;
    PathResult toPickup = Dijkstra::shortestPath(cityMap.graph(), d->areaId, r->pickup, &trace);
    startMotion(*d, toPickup);
    trace.add("HashTable", "find", "O(1) avg", d->name + " accepted " + rideTag(r->id));
    saveRides();
    if (d->motion.active()) {
        schedule(EventType::REACHED_PICKUP, *r, d->motion.endTime(), trace);
    } else {
        onReachedPickup(*r, trace);
    }
    return okResult(r->id, "Ride accepted");
}

OpResult RideSystem::rejectOffer(int driverId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    if (d->status != DriverStatus::OFFERED) return errorResult(409, "NO_OFFER", "No active offer (it may have expired)");
    Ride* r = findRide(d->rideId);
    d->status = DriverStatus::AVAILABLE;
    d->rideId = -1;
    if (r == NULL || r->offerDriverId != d->id) return okResult(-1, "Offer rejected");
    r->declined.pushFront(d->id);
    r->offerDriverId = -1;
    r->eventVersion++;
    trace.add("LinkedList", "pushFront", "O(1)", d->name + " declined " + rideTag(r->id));
    offerNext(*r, trace);
    return okResult(r->id, "Offer rejected");
}

OpResult RideSystem::goOnline(int driverId, int area, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    if (d->status == DriverStatus::PENDING) return errorResult(403, "NOT_APPROVED", "Your account is waiting for admin approval");
    if (d->status == DriverStatus::REJECTED) return errorResult(403, "REJECTED", "Your registration was rejected");
    if (!cityMap.isValidArea(area)) return errorResult(400, "INVALID_AREA", "Unknown area");
    if (d->status != DriverStatus::OFFLINE && d->status != DriverStatus::AVAILABLE) {
        return errorResult(409, "ON_RIDE", "Finish your current ride first");
    }
    d->status = DriverStatus::AVAILABLE;
    d->areaId = area;
    d->motion.clear();
    trace.add("HashTable", "find", "O(1) avg", d->name + " is online at " + cityMap.areaName(area));
    serveWaitingQueue(trace);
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
    if (d->status == DriverStatus::OFFERED) rejectOffer(d->id, trace);
    d->status = DriverStatus::OFFLINE;
    return okResult(d->id, "You are offline");
}

void RideSystem::onReachedPickup(Ride& r, DSTrace& trace) {
    Driver* d = users.findDriver(r.driverId);
    if (d == NULL) return;
    d->areaId = r.pickup;
    d->motion.clear();
    d->reachedTarget = true;
    if (d->isDemo) {
        driverArrived(d->id, trace);
        startTrip(d->id, trace);
    }
}

void RideSystem::onReachedDrop(Ride& r, DSTrace& trace) {
    Driver* d = users.findDriver(r.driverId);
    if (d == NULL) return;
    d->areaId = r.drop;
    d->motion.clear();
    d->reachedTarget = true;
    if (d->isDemo) {
        int rideId = r.id;
        completeTrip(d->id, trace);
        Rider* rider = users.findRider(r.riderId);
        if (rider != NULL && rider->isDemo) rateRide(rider->id, rideId, 3 + (int)(rng() % 3), trace);
    }
}

OpResult RideSystem::driverArrived(int driverId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    Ride* r = findRide(d->rideId);
    if (d->status != DriverStatus::TO_PICKUP || r == NULL || r->status != RideStatus::ASSIGNED) {
        return errorResult(409, "WRONG_STATE", "You are not on the way to a pickup");
    }
    if (!d->reachedTarget) return errorResult(409, "NOT_THERE_YET", "The car has not reached the pickup yet");
    r->status = RideStatus::ARRIVED;
    d->status = DriverStatus::AT_PICKUP;
    d->reachedTarget = false;
    trace.add("HashTable", "find", "O(1) avg", d->name + " arrived for " + rideTag(r->id));
    saveRides();
    return okResult(r->id, "Rider has been told you arrived");
}

OpResult RideSystem::startTrip(int driverId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    Ride* r = findRide(d->rideId);
    if (d->status != DriverStatus::AT_PICKUP || r == NULL || r->status != RideStatus::ARRIVED) {
        return errorResult(409, "WRONG_STATE", "Press Arrived at the pickup first");
    }
    PathResult trip = Dijkstra::shortestPath(cityMap.graph(), r->pickup, r->drop, &trace);
    if (!trip.found) {
        cancelWithReason(*r, "Destination unreachable due to road block", trace);
        return errorResult(409, "UNREACHABLE", "Destination unreachable due to road block, ride cancelled");
    }
    r->status = RideStatus::IN_PROGRESS;
    r->waitSeconds = clock - r->requestTime;
    r->eventVersion++;
    setTrip(*r, trip);
    d->status = DriverStatus::ON_TRIP;
    startMotion(*d, trip);
    if (d->motion.active()) schedule(EventType::REACHED_DROP, *r, d->motion.endTime(), trace);
    saveRides();
    return okResult(r->id, "Trip started");
}

OpResult RideSystem::completeTrip(int driverId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    Ride* r = findRide(d->rideId);
    if (d->status != DriverStatus::ON_TRIP || r == NULL || r->status != RideStatus::IN_PROGRESS) {
        return errorResult(409, "WRONG_STATE", "You have no trip in progress");
    }
    if (!d->reachedTarget) return errorResult(409, "NOT_THERE_YET", "The car has not reached the drop yet");
    d->earnings += r->fare;
    d->trips++;
    d->areaId = r->drop;
    d->status = DriverStatus::AVAILABLE;
    d->rideId = -1;
    d->reachedTarget = false;
    finishRide(*r, RideStatus::COMPLETED, "", trace);
    users.saveDrivers();
    serveWaitingQueue(trace);
    return okResult(r->id, "Trip completed, Rs " + to_string(r->fare) + " earned");
}

void RideSystem::finishRide(Ride& r, RideStatus status, string reason, DSTrace& trace) {
    r.status = status;
    r.cancelReason = reason;
    r.finishedAt = epochSeconds();
    r.eventVersion++;
    clearCandidates(r);
    active.remove(r.id);
    Rider* rider = users.findRider(r.riderId);
    if (rider != NULL) {
        rider->activeRideId = -1;
        rider->history.pushFront(r.id);
    }
    Driver* d = users.findDriver(r.driverId);
    if (d != NULL) d->history.pushFront(r.id);
    trace.add("LinkedList", "pushFront", "O(1)", rideTag(r.id) + " added to ride history");
    saveRides();
}

// the driver stops at the closer end of the road he is on and becomes free
void RideSystem::releaseDriver(Driver& d, DSTrace& trace) {
    d.areaId = nearestNode(d);
    d.motion.clear();
    d.status = DriverStatus::AVAILABLE;
    d.rideId = -1;
    d.reachedTarget = false;
    trace.add("HashTable", "find", "O(1) avg", d.name + " is free again at " + cityMap.areaName(d.areaId));
}

void RideSystem::cancelWithReason(Ride& r, string reason, DSTrace& trace) {
    bool driverFreed = false;
    if (r.status == RideStatus::WAITING) {
        if (r.offerDriverId != -1) {
            Driver* offered = users.findDriver(r.offerDriverId);
            if (offered != NULL) {
                offered->status = DriverStatus::AVAILABLE;
                offered->rideId = -1;
                users.notify(*offered, "Offer for " + rideTag(r.id) + " was cancelled");
                driverFreed = true;
            }
            r.offerDriverId = -1;
        }
        if (r.inQueue) {
            waiting.removeById(r.id);
            r.inQueue = false;
            trace.add("LinkedQueue", "removeById", "O(n)", rideTag(r.id) + " removed from the waiting queue");
        }
        pendingPerArea.addTo(r.pickup, -1);
    }
    Driver* d = users.findDriver(r.driverId);
    if (d != NULL && d->rideId == r.id) {
        users.notify(*d, rideTag(r.id) + " was cancelled: " + reason);
        releaseDriver(*d, trace);
        driverFreed = true;
    }
    finishRide(r, RideStatus::CANCELLED, reason, trace);
    if (driverFreed) serveWaitingQueue(trace);
}

OpResult RideSystem::cancelRide(int riderId, DSTrace& trace) {
    Rider* rider = users.findRider(riderId);
    if (rider == NULL) return errorResult(404, "RIDER_NOT_FOUND", "Rider account not found");
    Ride* r = findRide(rider->activeRideId);
    if (r == NULL) return errorResult(409, "NO_ACTIVE_RIDE", "You have no active ride");
    if (r->status != RideStatus::WAITING && r->status != RideStatus::ASSIGNED) {
        return errorResult(409, "CANCEL_NOT_ALLOWED", "The driver has arrived, the ride can no longer be cancelled");
    }
    cancelWithReason(*r, "Cancelled by rider", trace);
    return okResult(r->id, "Ride cancelled");
}

OpResult RideSystem::rateRide(int riderId, int rideId, int stars, DSTrace& trace) {
    if (stars < 1 || stars > 5) return errorResult(400, "INVALID_RATING", "Rating must be between 1 and 5");
    Ride* r = findRide(rideId);
    trace.add("HashTable", "find", "O(1) avg", rideTag(rideId) + (r != NULL ? " found" : " not found"));
    if (r == NULL || r->riderId != riderId) return errorResult(404, "RIDE_NOT_FOUND", "No such ride in your history");
    if (r->status != RideStatus::COMPLETED) return errorResult(409, "NOT_COMPLETED", "Only completed rides can be rated");
    if (r->rating != 0) return errorResult(409, "ALREADY_RATED", "You already rated this ride");
    Driver* d = users.findDriver(r->driverId);
    if (d == NULL) return errorResult(404, "DRIVER_NOT_FOUND", "Driver account not found");
    r->rating = stars;
    users.addRating(*d, stars, trace);
    users.notify(*d, "You got " + to_string(stars) + " stars for " + rideTag(r->id));
    saveRides();
    return okResult(r->id, "Thanks for rating");
}

OpResult RideSystem::approveDriver(int driverId, DSTrace& trace) {
    return users.approveDriver(driverId, trace);
}

OpResult RideSystem::rejectDriver(int driverId, DSTrace& trace) {
    return users.rejectDriver(driverId, trace);
}
