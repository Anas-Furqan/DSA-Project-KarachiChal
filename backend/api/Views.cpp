#include "api/Views.h"

using namespace std;

// Karachi is UTC+5, used for "today" and the rides per hour chart
long long karachiDay(long long epoch) {
    return (epoch + 5 * 3600) / 86400;
}

json driverPublicJson(const Driver& d) {
    json j;
    j["id"] = d.id;
    j["name"] = d.name;
    j["type"] = rideTypeName(d.type);
    j["plate"] = d.plate;
    j["phone"] = d.phone;
    j["rating"] = d.rating / 100.0;
    j["ratingCount"] = d.ratingCount;
    return j;
}

json driverLiveJson(const Driver& d, const RideSystem& sys) {
    json j = driverPublicJson(d);
    DriverPosition pos = sys.positionOf(d);
    j["status"] = driverStatusName(d.status);
    j["areaId"] = d.areaId;
    j["areaName"] = sys.map().areaName(d.areaId);
    j["lat"] = pos.lat;
    j["lng"] = pos.lng;
    j["rideId"] = d.rideId;
    j["reachedTarget"] = d.reachedTarget;
    j["etaSeconds"] = sys.etaSeconds(d);
    json legs = json::array();
    if (d.motion.active()) {
        for (int i = d.motion.legAt(sys.now()); i < d.motion.legCount; i++) {
            json leg;
            leg["from"] = d.motion.nodes[i];
            leg["to"] = d.motion.nodes[i + 1];
            leg["start"] = d.motion.legStart[i];
            leg["end"] = d.motion.legEnd[i];
            legs.push_back(leg);
        }
    }
    j["legs"] = legs;
    return j;
}

json driverProfileJson(const Driver& d, const RideSystem& sys) {
    json j = driverPublicJson(d);
    j["phone"] = d.phone;
    j["status"] = driverStatusName(d.status);
    j["homeArea"] = d.homeArea;
    j["areaId"] = d.areaId;
    j["areaName"] = sys.map().areaName(d.areaId);
    j["trips"] = d.trips;
    j["earnings"] = d.earnings;
    j["cancelCount"] = d.cancelCount;
    j["cnic"] = d.cnic;
    j["vehicleModel"] = d.vehicleModel;
    j["vehicleColor"] = d.vehicleColor;
    j["rejectReason"] = d.rejectReason;
    j["isDemo"] = d.isDemo;
    j["createdAt"] = d.createdAt;
    double today = 0;
    long long day = karachiDay(epochSeconds());
    for (ListNode* p = d.history.getHead(); p != NULL; p = p->next) {
        Ride* r = sys.findRide(p->value);
        if (r != NULL && r->status == RideStatus::COMPLETED && karachiDay(r->finishedAt) == day) today += r->fare;
    }
    j["earningsToday"] = today;
    return j;
}

json riderJson(const Rider& r) {
    json j;
    j["id"] = r.id;
    j["name"] = r.name;
    j["phone"] = r.phone;
    j["activeRideId"] = r.activeRideId;
    j["rides"] = r.history.size();
    j["rating"] = r.ratingCount > 0 ? r.ratingSum / r.ratingCount : 0;
    j["ratingCount"] = r.ratingCount;
    j["cancelCount"] = r.cancelCount;
    j["blocked"] = r.blocked;
    j["createdAt"] = r.createdAt;
    return j;
}

json rideJson(const Ride& r, const RideSystem& sys) {
    const CityMap& cityMap = sys.map();
    json j;
    j["id"] = r.id;
    j["status"] = rideStatusName(r.status);
    j["type"] = rideTypeName(r.type);
    j["pickup"] = r.pickup;
    j["drop"] = r.drop;
    j["pickupName"] = cityMap.areaName(r.pickup);
    j["dropName"] = cityMap.areaName(r.drop);
    j["distanceKm"] = r.distanceKm;
    j["surge"] = r.surge;
    j["fare"] = r.fare;
    j["createdAt"] = r.createdAt;
    j["finishedAt"] = r.finishedAt;
    j["waitSeconds"] = r.waitSeconds;
    j["rating"] = r.rating;
    j["cancelReason"] = r.cancelReason;
    j["estimatedFare"] = r.estimatedFare;
    j["offerFare"] = r.offerFare;
    j["minFare"] = minimumFare(sys.settings(), r.estimatedFare);
    j["maxFare"] = maximumFare(sys.settings(), r.estimatedFare);
    j["secondsLeft"] = r.status == RideStatus::SEARCHING ? r.expiresAt - sys.now() : 0;
    j["nearbyCount"] = r.nearbyCount;
    j["cancelledBy"] = roleName(r.cancelledBy);
    j["riderRating"] = r.riderRating;
    json trip = json::array();
    for (int i = 0; i < r.tripCount; i++) trip.push_back(r.tripNodes[i]);
    j["tripNodes"] = trip;
    Rider* rider = sys.accounts().findRider(r.riderId);
    j["riderName"] = rider != NULL ? rider->name : "Deleted rider";
    j["riderStars"] = rider != NULL && rider->ratingCount > 0 ? rider->ratingSum / rider->ratingCount : 0;
    j["riderPhone"] = rider != NULL ? rider->phone : "";
    Driver* d = sys.accounts().findDriver(r.driverId);
    if (d != NULL) {
        j["driver"] = driverPublicJson(*d);
    } else {
        j["driver"] = nullptr;
    }
    return j;
}

json bidJson(const Bid& b, const RideSystem& sys) {
    json j;
    j["driverId"] = b.driverId;
    j["price"] = b.price;
    j["pickupKm"] = b.pickupKm;
    j["etaMinutes"] = b.etaMinutes;
    j["secondsLeft"] = b.expiresAt - sys.now();
    Driver* d = sys.accounts().findDriver(b.driverId);
    if (d != NULL) j["driver"] = driverPublicJson(*d);
    return j;
}

// newest first, straight from the linked list
json historyJson(const LinkedList& history, const RideSystem& sys) {
    json list = json::array();
    for (ListNode* p = history.getHead(); p != NULL; p = p->next) {
        Ride* r = sys.findRide(p->value);
        if (r != NULL) list.push_back(rideJson(*r, sys));
    }
    return list;
}
