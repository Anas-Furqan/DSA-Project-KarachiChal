#pragma once
#include <string>

#include "ds/Graph.h"
#include "ds/LinkedList.h"
#include "ds/MinHeap.h"

using namespace std;

const int RIDE_TYPE_COUNT = 3;
const double CAR_SPEED_KMH = 30.0;
const int MAX_NEARBY = 10;
const int MIN_FARE_PERCENT = 80;
const double SEARCH_RADIUS_KM = 8.0;
const int REQUEST_TIMEOUT_SECONDS = 120;
const int BID_TIMEOUT_SECONDS = 30;
const double MAX_FARE_MULTIPLIER = 2.0;
const int DEFAULT_DEMO_SPEED = 10;

enum class RideType { BIKE, MINI, AC };
enum class DriverStatus { PENDING, REJECTED, SUSPENDED, OFFLINE, AVAILABLE, TO_PICKUP, AT_PICKUP, ON_TRIP };
enum class RideStatus { SEARCHING, EXPIRED, ACCEPTED, DRIVER_ARRIVING, ARRIVED, ON_TRIP, COMPLETED, CANCELLED };
enum class EventType { REQUEST_EXPIRE, BID_EXPIRE, REACHED_PICKUP, REACHED_DROP, DEMO_BID, DEMO_PICK };
enum class Role { NONE, RIDER, DRIVER, ADMIN };

string rideTypeName(RideType t);
bool parseRideType(string text, RideType& out);
string driverStatusName(DriverStatus s);
bool parseDriverStatus(string text, DriverStatus& out);
string rideStatusName(RideStatus s);
bool parseRideStatus(string text, RideStatus& out);
string eventTypeName(EventType e);
string roleName(Role r);
bool parseRole(string text, Role& out);
bool isFinished(RideStatus s);
// values the admin can change in Settings; they start at the constants above
struct Settings {
    int minFarePercent;
    double searchRadiusKm;
    int requestTimeoutSeconds;
    int bidTimeoutSeconds;
    double maxFareMultiplier;
    int baseFare[RIDE_TYPE_COUNT];
    int perKmFare[RIDE_TYPE_COUNT];
    int demoSpeed;
};

Settings defaultSettings();
int computeFare(const Settings& s, RideType t, double km, double surge);
int minimumFare(const Settings& s, int estimatedFare);
int maximumFare(const Settings& s, int estimatedFare);

struct OpResult {
    bool ok;
    int httpStatus;
    string code;
    string message;
    int id;
};

OpResult okResult(int id, string message);
OpResult errorResult(int httpStatus, string code, string message);

long long epochSeconds();

// Leg i goes nodes[i] -> nodes[i+1] between legStart[i] and legEnd[i] (seconds on the system clock).
struct Motion {
    int nodes[MAX_ROUTE];
    int roads[MAX_ROUTE];
    double legStart[MAX_ROUTE];
    double legEnd[MAX_ROUTE];
    int legCount;

    bool active() const;
    double endTime() const;
    int legAt(double t) const;
    void clear();
};

// one driver's price for one request; he can update it, which bumps the version
struct Bid {
    int driverId;
    int price;
    double pickupKm;
    double etaMinutes;
    double expiresAt;
    int version;
    bool active;
};

struct Ride {
    int id;
    int riderId;
    int driverId;
    int pickup;
    int drop;
    RideType type;
    RideStatus status;
    double distanceKm;
    double surge;
    int estimatedFare;
    int offerFare;
    int fare;
    long long createdAt;
    long long finishedAt;
    double requestTime;
    double expiresAt;
    double waitSeconds;
    int tripNodes[MAX_ROUTE];
    int tripCount;
    string cancelReason;
    Role cancelledBy;
    int rating;
    int riderRating;
    int eventVersion;
    int nearby[MAX_NEARBY];
    double nearbyKm[MAX_NEARBY];
    int nearbyCount;
    LinkedList skipped;
    Bid bids[MAX_NEARBY];
    int bidCount;
    MinHeap* bidHeap;
    double* pickupDist;
    bool inQueue;
    bool demoPickScheduled;
};

// what a driver fills in at signup, or the admin in Create / Edit
struct DriverInfo {
    string name;
    string phone;
    string password;
    string vehicleType;
    string plate;
    int homeArea;
    string cnic;
    string vehicleModel;
    string vehicleColor;
};

struct Rider {
    int id;
    string name;
    string phone;
    string passwordHash;
    int activeRideId;
    double ratingSum;
    int ratingCount;
    int cancelCount;
    bool blocked;
    bool isDemo;
    long long createdAt;
    LinkedList history;
};

struct Driver {
    int id;
    string name;
    string phone;
    string passwordHash;
    RideType type;
    string plate;
    int homeArea;
    string cnic;
    string vehicleModel;
    string vehicleColor;
    string rejectReason;
    DriverStatus status;
    int areaId;
    double ratingSum;
    int ratingCount;
    int rating;
    double earnings;
    int trips;
    int rideId;
    int cancelCount;
    Motion motion;
    bool reachedTarget;
    bool isDemo;
    long long createdAt;
    LinkedList history;
    LinkedList notifications;
};
