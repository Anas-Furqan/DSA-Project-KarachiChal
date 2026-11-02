#include "core/Models.h"
#include <chrono>
#include <cmath>

using namespace std;

string upperCase(string text) {
    string upper = "";
    for (int i = 0; i < (int)text.size(); i++) {
        char c = text[i];
        if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
        upper += c;
    }
    return upper;
}

string rideTypeName(RideType t) {
    if (t == RideType::BIKE) return "BIKE";
    if (t == RideType::MINI) return "MINI";
    return "AC";
}

bool parseRideType(string text, RideType& out) {
    for (int i = 0; i < RIDE_TYPE_COUNT; i++) {
        if (upperCase(text) == rideTypeName((RideType)i)) {
            out = (RideType)i;
            return true;
        }
    }
    return false;
}

string driverStatusName(DriverStatus s) {
    string names[8] = {"PENDING", "REJECTED", "SUSPENDED", "OFFLINE", "AVAILABLE", "TO_PICKUP", "AT_PICKUP", "ON_TRIP"};
    return names[(int)s];
}

bool parseDriverStatus(string text, DriverStatus& out) {
    for (int i = 0; i < 8; i++) {
        if (text == driverStatusName((DriverStatus)i)) {
            out = (DriverStatus)i;
            return true;
        }
    }
    return false;
}

string rideStatusName(RideStatus s) {
    string names[8] = {"SEARCHING", "EXPIRED", "ACCEPTED", "DRIVER_ARRIVING", "ARRIVED", "ON_TRIP", "COMPLETED", "CANCELLED"};
    return names[(int)s];
}

bool parseRideStatus(string text, RideStatus& out) {
    for (int i = 0; i < 8; i++) {
        if (text == rideStatusName((RideStatus)i)) {
            out = (RideStatus)i;
            return true;
        }
    }
    return false;
}

bool isFinished(RideStatus s) {
    return s == RideStatus::COMPLETED || s == RideStatus::CANCELLED || s == RideStatus::EXPIRED;
}

string eventTypeName(EventType e) {
    string names[6] = {"REQUEST_EXPIRE", "BID_EXPIRE", "REACHED_PICKUP", "REACHED_DROP", "DEMO_BID", "DEMO_PICK"};
    return names[(int)e];
}

string roleName(Role r) {
    if (r == Role::RIDER) return "rider";
    if (r == Role::DRIVER) return "driver";
    if (r == Role::ADMIN) return "admin";
    return "none";
}

bool parseRole(string text, Role& out) {
    for (int i = 0; i < 4; i++) {
        if (text == roleName((Role)i)) {
            out = (Role)i;
            return true;
        }
    }
    return false;
}

Settings defaultSettings() {
    Settings s;
    s.minFarePercent = MIN_FARE_PERCENT;
    s.searchRadiusKm = SEARCH_RADIUS_KM;
    s.requestTimeoutSeconds = REQUEST_TIMEOUT_SECONDS;
    s.bidTimeoutSeconds = BID_TIMEOUT_SECONDS;
    s.maxFareMultiplier = MAX_FARE_MULTIPLIER;
    s.baseFare[(int)RideType::BIKE] = 60;
    s.perKmFare[(int)RideType::BIKE] = 25;
    s.baseFare[(int)RideType::MINI] = 120;
    s.perKmFare[(int)RideType::MINI] = 40;
    s.baseFare[(int)RideType::AC] = 180;
    s.perKmFare[(int)RideType::AC] = 55;
    s.demoSpeed = DEFAULT_DEMO_SPEED;
    return s;
}

int computeFare(const Settings& s, RideType t, double km, double surge) {
    return (int)round((s.baseFare[(int)t] + s.perKmFare[(int)t] * km) * surge);
}

int minimumFare(const Settings& s, int estimatedFare) {
    return (int)ceil(estimatedFare * s.minFarePercent / 100.0);
}

int maximumFare(const Settings& s, int estimatedFare) {
    return (int)floor(estimatedFare * s.maxFareMultiplier);
}

OpResult okResult(int id, string message) {
    OpResult r;
    r.ok = true;
    r.httpStatus = 200;
    r.code = "";
    r.message = message;
    r.id = id;
    return r;
}

OpResult errorResult(int httpStatus, string code, string message) {
    OpResult r;
    r.ok = false;
    r.httpStatus = httpStatus;
    r.code = code;
    r.message = message;
    r.id = -1;
    return r;
}

bool Motion::active() const {
    return legCount > 0;
}

double Motion::endTime() const {
    if (legCount == 0) return 0;
    return legEnd[legCount - 1];
}

int Motion::legAt(double t) const {
    for (int i = 0; i < legCount; i++) {
        if (t < legEnd[i]) return i;
    }
    return legCount - 1;
}

void Motion::clear() {
    legCount = 0;
}

long long epochSeconds() {
    return chrono::duration_cast<chrono::seconds>(chrono::system_clock::now().time_since_epoch()).count();
}
