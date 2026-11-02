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

Ride* RideSystem::driverRide(Driver& d) {
    Ride* r = findRide(d.rideId);
    if (r == NULL || r->driverId != d.id) return NULL;
    return r;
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
    if (!d->isDemo) return;
    int rideId = r.id;
    completeTrip(d->id, trace);
    rateRider(d->id, rideId, 4 + (int)(rng() % 2), trace);
    Rider* rider = users.findRider(r.riderId);
    if (rider != NULL && rider->isDemo) rateDriver(rider->id, rideId, 3 + (int)(rng() % 3), trace);
}

OpResult RideSystem::driverArrived(int driverId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    Ride* r = driverRide(*d);
    if (d->status != DriverStatus::TO_PICKUP || r == NULL || r->status != RideStatus::DRIVER_ARRIVING) {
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
    Ride* r = driverRide(*d);
    if (d->status != DriverStatus::AT_PICKUP || r == NULL || r->status != RideStatus::ARRIVED) {
        return errorResult(409, "WRONG_STATE", "Press Arrived at the pickup first");
    }
    PathResult trip = Dijkstra::shortestPath(cityMap.graph(), r->pickup, r->drop, &trace);
    if (!trip.found) {
        cancelWithReason(*r, "Destination unreachable due to road block", Role::NONE, trace);
        return errorResult(409, "UNREACHABLE", "Destination unreachable due to road block, ride cancelled");
    }
    r->status = RideStatus::ON_TRIP;
    r->waitSeconds = clock - r->requestTime;
    r->eventVersion++;
    setTrip(*r, trip);
    d->status = DriverStatus::ON_TRIP;
    startMotion(*d, trip);
    if (d->motion.active()) schedule(EventType::REACHED_DROP, *r, d->motion.endTime(), 0, r->eventVersion, trace);
    saveRides();
    return okResult(r->id, "Trip started");
}

OpResult RideSystem::completeTrip(int driverId, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    Ride* r = driverRide(*d);
    if (d->status != DriverStatus::ON_TRIP || r == NULL || r->status != RideStatus::ON_TRIP) {
        return errorResult(409, "WRONG_STATE", "You have no trip in progress");
    }
    if (!d->reachedTarget) return errorResult(409, "NOT_THERE_YET", "The car has not reached the drop yet");
    d->earnings += r->fare;
    d->trips++;
    d->areaId = r->drop;
    d->status = DriverStatus::AVAILABLE;
    d->rideId = -1;
    d->reachedTarget = false;
    finishRide(*r, RideStatus::COMPLETED, "", Role::NONE, trace);
    users.saveDrivers();
    recordActivity(d->name + " completed " + rideTag(r->id) + ", Rs " + to_string(r->fare));
    addDriverToSearches(*d, trace);
    return okResult(r->id, "Trip completed, Rs " + to_string(r->fare) + " earned");
}

void RideSystem::finishRide(Ride& r, RideStatus status, string reason, Role by, DSTrace& trace) {
    closeSearch(r);
    r.status = status;
    r.cancelReason = reason;
    r.cancelledBy = by;
    r.finishedAt = epochSeconds();
    r.eventVersion++;
    active.remove(r.id);
    Rider* rider = users.findRider(r.riderId);
    if (rider != NULL) {
        rider->activeRideId = -1;
        rider->history.pushFront(r.id);
    }
    Driver* d = users.findDriver(r.driverId);
    if (d != NULL) d->history.pushFront(r.id);
    trace.add("LinkedList", "pushFront", "O(1)", rideTag(r.id) + " added to ride history (" + rideStatusName(status) + ")");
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
    addDriverToSearches(d, trace);
}

void RideSystem::cancelWithReason(Ride& r, string reason, Role by, DSTrace& trace) {
    Driver* d = users.findDriver(r.driverId);
    bool freeDriver = d != NULL && d->rideId == r.id;
    if (freeDriver && by != Role::DRIVER) users.notify(*d, rideTag(r.id) + " was cancelled: " + reason);
    finishRide(r, RideStatus::CANCELLED, reason, by, trace);
    if (freeDriver) releaseDriver(*d, trace);
    string who = by == Role::NONE ? "the system" : "the " + roleName(by);
    recordActivity(rideTag(r.id) + " cancelled by " + who + ": " + reason);
}

static OpResult checkReason(string reason) {
    bool blank = true;
    for (int i = 0; i < (int)reason.size(); i++) {
        if (reason[i] != ' ') blank = false;
    }
    if (blank) return errorResult(400, "MISSING_FIELD", "Please choose a reason");
    if ((int)reason.size() > MAX_REASON_LENGTH) return errorResult(400, "INVALID_REASON", "Reason is too long");
    return okResult(0, "");
}

OpResult RideSystem::cancelByRider(int riderId, string reason, DSTrace& trace) {
    Rider* rider = users.findRider(riderId);
    if (rider == NULL) return errorResult(404, "RIDER_NOT_FOUND", "Rider account not found");
    OpResult check = checkReason(reason);
    if (!check.ok) return check;
    Ride* r = findRide(rider->activeRideId);
    if (r == NULL) return errorResult(409, "NO_ACTIVE_RIDE", "You have no active ride");
    if (r->status == RideStatus::ON_TRIP) return errorResult(409, "CANCEL_NOT_ALLOWED", "The trip has started and can no longer be cancelled");
    rider->cancelCount++;
    users.saveRiders();
    cancelWithReason(*r, reason, Role::RIDER, trace);
    return okResult(r->id, "Ride cancelled");
}

OpResult RideSystem::cancelByDriver(int driverId, string reason, DSTrace& trace) {
    OpResult error;
    Driver* d = driverOrError(driverId, error);
    if (d == NULL) return error;
    OpResult check = checkReason(reason);
    if (!check.ok) return check;
    Ride* r = driverRide(*d);
    if (r == NULL) return errorResult(409, "NO_ACTIVE_RIDE", "You have no active ride");
    if (r->status == RideStatus::ON_TRIP) return errorResult(409, "CANCEL_NOT_ALLOWED", "The trip has started and can no longer be cancelled");
    d->cancelCount++;
    users.saveDrivers();
    cancelWithReason(*r, reason, Role::DRIVER, trace);
    return okResult(r->id, "Ride cancelled");
}

OpResult RideSystem::rateDriver(int riderId, int rideId, int stars, DSTrace& trace) {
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

OpResult RideSystem::rateRider(int driverId, int rideId, int stars, DSTrace& trace) {
    if (stars < 1 || stars > 5) return errorResult(400, "INVALID_RATING", "Rating must be between 1 and 5");
    Ride* r = findRide(rideId);
    if (r == NULL || r->driverId != driverId) return errorResult(404, "RIDE_NOT_FOUND", "No such ride in your history");
    if (r->status != RideStatus::COMPLETED) return errorResult(409, "NOT_COMPLETED", "Only completed rides can be rated");
    if (r->riderRating != 0) return errorResult(409, "ALREADY_RATED", "You already rated this rider");
    Rider* rider = users.findRider(r->riderId);
    if (rider == NULL) return errorResult(404, "RIDER_NOT_FOUND", "Rider account not found");
    r->riderRating = stars;
    users.addRiderRating(*rider, stars, trace);
    saveRides();
    return okResult(r->id, "Thanks for rating the rider");
}

OpResult RideSystem::approveDriver(int driverId, DSTrace& trace) {
    return users.approveDriver(driverId, trace);
}

OpResult RideSystem::rejectDriver(int driverId, string reason, DSTrace& trace) {
    return users.rejectDriver(driverId, reason, trace);
}
