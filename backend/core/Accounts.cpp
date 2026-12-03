#include "core/Accounts.h"
#include <chrono>
#include <cmath>
#include <cstdio>

#include "core/CityMap.h"
#include "core/Storage.h"

using namespace std;

const string ADMIN_PHONE = "admin";

Accounts::Accounts() {
    dataFolder = "data/";
    adminPassword = "admin123";
    riderCapacity = 16;
    riders = new Rider*[riderCapacity];
    numRiders = 0;
    driverCapacity = 16;
    drivers = new Driver*[driverCapacity];
    numDrivers = 0;
    noteCapacity = 64;
    noteTexts = new string[noteCapacity];
    noteTimes = new long long[noteCapacity];
    numNotes = 0;
    nextRiderId = 1;
    nextDriverId = 1;
    rng.seed((unsigned)chrono::steady_clock::now().time_since_epoch().count());
}

Accounts::~Accounts() {
    clear();
    delete[] riders;
    delete[] drivers;
    delete[] noteTexts;
    delete[] noteTimes;
}

void Accounts::clear() {
    for (int i = 0; i < numRiders; i++) delete riders[i];
    for (int i = 0; i < numDrivers; i++) delete drivers[i];
    numRiders = 0;
    numDrivers = 0;
    numNotes = 0;
    nextRiderId = 1;
    nextDriverId = 1;
    riderIndex.clear();
    driverIndex.clear();
    phoneIndex.clear();
    plateIndex.clear();
    sessionUser.clear();
    sessionSeen.clear();
    pending.clear();
    ratings.clear();
}

// used by "Reset demo data": accounts stay, everything learned from rides is cleared
void Accounts::resetRideStats() {
    for (int i = 0; i < numDrivers; i++) {
        Driver* d = drivers[i];
        d->ratingSum = 0;
        d->ratingCount = 0;
        d->rating = 0;
        d->earnings = 0;
        d->trips = 0;
        d->cancelCount = 0;
        d->rideId = -1;
        d->motion.clear();
        d->reachedTarget = false;
        if (d->status == DriverStatus::TO_PICKUP || d->status == DriverStatus::AT_PICKUP || d->status == DriverStatus::ON_TRIP) {
            d->status = DriverStatus::AVAILABLE;
        }
        d->history.clear();
        d->notifications.clear();
    }
    for (int i = 0; i < numRiders; i++) {
        Rider* r = riders[i];
        r->activeRideId = -1;
        r->ratingSum = 0;
        r->ratingCount = 0;
        r->cancelCount = 0;
        r->history.clear();
    }
    ratings.clear();
    saveDrivers();
    saveRiders();
}

void Accounts::setDataFolder(string folder) {
    dataFolder = folder;
}

void Accounts::setAdminPassword(string password) {
    adminPassword = password;
}

// FNV-1a, repeated 1000 times and salted with the phone number.
// Good enough for a course project, not real security.
string Accounts::hashPassword(string phone, string password) {
    unsigned int h = 2166136261u;
    string text = "kc:" + phone + ":" + password;
    for (int round = 0; round < 1000; round++) {
        for (int i = 0; i < (int)text.size(); i++) {
            h = h ^ (unsigned char)text[i];
            h = h * 16777619u;
        }
        text = to_string(h) + password;
    }
    char buf[16];
    snprintf(buf, sizeof(buf), "%08x", h);
    return buf;
}

string Accounts::normalizePlate(string plate) {
    string out = "";
    for (int i = 0; i < (int)plate.size(); i++) {
        char c = plate[i];
        if (c == ' ' || c == '-') continue;
        if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
        out += c;
    }
    return out;
}

string Accounts::newToken(Role role) {
    string token = "R-";
    if (role == Role::DRIVER) token = "D-";
    if (role == Role::ADMIN) token = "A-";
    const char* hex = "0123456789abcdef";
    for (int i = 0; i < 24; i++) token += hex[rng() % 16];
    return token;
}

void Accounts::addRiderRecord(Rider* r) {
    if (numRiders == riderCapacity) {
        Rider** bigger = new Rider*[riderCapacity * 2];
        for (int i = 0; i < numRiders; i++) bigger[i] = riders[i];
        delete[] riders;
        riders = bigger;
        riderCapacity = riderCapacity * 2;
    }
    riders[numRiders] = r;
    riderIndex.insert(r->id, numRiders);
    phoneIndex.insert(r->phone, r->id);
    numRiders++;
    if (r->id >= nextRiderId) nextRiderId = r->id + 1;
}

// phoneIndex keeps rider ids as positive and driver ids as negative numbers
void Accounts::addDriverRecord(Driver* d) {
    if (numDrivers == driverCapacity) {
        Driver** bigger = new Driver*[driverCapacity * 2];
        for (int i = 0; i < numDrivers; i++) bigger[i] = drivers[i];
        delete[] drivers;
        drivers = bigger;
        driverCapacity = driverCapacity * 2;
    }
    drivers[numDrivers] = d;
    driverIndex.insert(d->id, numDrivers);
    phoneIndex.insert(d->phone, -d->id);
    plateIndex.insert(d->plate, d->id);
    numDrivers++;
    if (d->id >= nextDriverId) nextDriverId = d->id + 1;
    if (d->status == DriverStatus::PENDING) pending.enqueue(d->id);
    if (d->ratingCount > 0) ratings.insert(d->rating, d->id);
}

// ownKey is the phone table value of the account being edited (rider id, or minus the driver id), 0 when new
OpResult Accounts::checkCommonFields(string name, string phone, string password, int ownKey, bool passwordRequired) {
    string cleanName = CityMap::normalize(name);
    if (cleanName.empty()) return errorResult(400, "MISSING_FIELD", "Name is required");
    if ((int)name.size() > MAX_NAME_LENGTH) return errorResult(400, "INVALID_NAME", "Name must be at most 40 characters");
    int start = (!phone.empty() && phone[0] == '+') ? 1 : 0;
    int digits = (int)phone.size() - start;
    bool onlyDigits = true;
    for (int i = start; i < (int)phone.size(); i++) {
        if (phone[i] < '0' || phone[i] > '9') onlyDigits = false;
    }
    if (phone.empty()) return errorResult(400, "MISSING_FIELD", "Phone number is required");
    if (!onlyDigits || digits < 10 || digits > 13) {
        return errorResult(400, "INVALID_PHONE", "Phone must be 10 to 13 digits, e.g. 03001234567");
    }
    if (password.empty() && passwordRequired) return errorResult(400, "MISSING_FIELD", "Password is required");
    if (!password.empty() && (int)password.size() < MIN_PASSWORD_LENGTH) {
        return errorResult(400, "SHORT_PASSWORD", "Password must be at least 6 characters");
    }
    if (password.size() > 64) return errorResult(400, "INVALID_PASSWORD", "Password must be at most 64 characters");
    int owner = 0;
    if (phoneIndex.find(phone, owner) && (ownKey == 0 || owner != ownKey)) {
        return errorResult(409, "DUPLICATE_PHONE", "This phone number is already registered");
    }
    return okResult(0, "");
}

OpResult Accounts::registerRider(string name, string phone, string password, bool isDemo) {
    OpResult check = checkCommonFields(name, phone, password, 0, true);
    if (!check.ok) return check;
    Rider* r = new Rider;
    r->id = nextRiderId;
    r->name = name;
    r->phone = phone;
    r->passwordHash = hashPassword(phone, password);
    r->activeRideId = -1;
    r->ratingSum = 0;
    r->ratingCount = 0;
    r->cancelCount = 0;
    r->blocked = false;
    r->isDemo = isDemo;
    r->createdAt = epochSeconds();
    addRiderRecord(r);
    saveRiders();
    return okResult(r->id, "Rider registered");
}

// checks every driver field; excludeId is the driver being edited (0 when creating)
OpResult Accounts::checkDriverInfo(const DriverInfo& info, int areaCount, int excludeId, bool passwordRequired, RideType& type,
                                   string& plate, string& cnic) {
    OpResult check = checkCommonFields(info.name, info.phone, info.password, -excludeId, passwordRequired);
    if (!check.ok) return check;
    if (!parseRideType(info.vehicleType, type)) return errorResult(400, "INVALID_RIDE_TYPE", "Vehicle type must be BIKE, MINI or AC");
    plate = normalizePlate(info.plate);
    if (plate.empty()) return errorResult(400, "MISSING_FIELD", "Plate number is required");
    bool plateOk = plate.size() >= 3 && plate.size() <= 10;
    for (int i = 0; i < (int)plate.size(); i++) {
        char c = plate[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) plateOk = false;
    }
    if (!plateOk) return errorResult(400, "INVALID_PLATE", "Plate must be 3 to 10 letters or digits, e.g. KHI-1234");
    int owner = 0;
    if (plateIndex.find(plate, owner) && owner != excludeId) {
        return errorResult(409, "DUPLICATE_PLATE", "This plate number is already registered");
    }
    if (info.homeArea < 0 || info.homeArea >= areaCount) return errorResult(400, "INVALID_AREA", "Unknown home area");
    cnic = "";
    if (!info.cnic.empty()) {
        string digits = "";
        for (int i = 0; i < (int)info.cnic.size(); i++) {
            char c = info.cnic[i];
            if (c >= '0' && c <= '9') {
                digits += c;
            } else if (c != '-' && c != ' ') {
                digits = "bad";
                break;
            }
        }
        if (digits.size() != 13) return errorResult(400, "INVALID_CNIC", "ID number must have 13 digits, e.g. 42101-1234567-1");
        cnic = digits.substr(0, 5) + "-" + digits.substr(5, 7) + "-" + digits.substr(12, 1);
    }
    if (info.vehicleModel.size() > 30 || info.vehicleColor.size() > 30) {
        return errorResult(400, "INVALID_FIELD", "Vehicle model and color must be at most 30 characters");
    }
    return okResult(0, "");
}

OpResult Accounts::createDriver(const DriverInfo& info, int areaCount, bool isDemo, bool approved) {
    RideType type;
    string plate;
    string cnic;
    OpResult check = checkDriverInfo(info, areaCount, 0, true, type, plate, cnic);
    if (!check.ok) return check;
    Driver* d = new Driver;
    d->id = nextDriverId;
    d->name = info.name;
    d->phone = info.phone;
    d->passwordHash = hashPassword(info.phone, info.password);
    d->type = type;
    d->plate = plate;
    d->homeArea = info.homeArea;
    d->cnic = cnic;
    d->vehicleModel = info.vehicleModel;
    d->vehicleColor = info.vehicleColor;
    d->rejectReason = "";
    d->status = approved ? DriverStatus::OFFLINE : DriverStatus::PENDING;
    d->areaId = info.homeArea;
    d->ratingSum = 0;
    d->ratingCount = 0;
    d->rating = 0;
    d->earnings = 0;
    d->trips = 0;
    d->rideId = -1;
    d->cancelCount = 0;
    d->motion.clear();
    d->reachedTarget = false;
    d->isDemo = isDemo;
    d->createdAt = epochSeconds();
    addDriverRecord(d);
    saveDrivers();
    if (approved) return okResult(d->id, "Driver created and approved");
    return okResult(d->id, "Driver registered, waiting for admin approval");
}

OpResult Accounts::registerDriver(string name, string phone, string password, string typeText, string plate, int homeArea,
                                  int areaCount, bool isDemo) {
    DriverInfo info;
    info.name = name;
    info.phone = phone;
    info.password = password;
    info.vehicleType = typeText;
    info.plate = plate;
    info.homeArea = homeArea;
    return createDriver(info, areaCount, isDemo, false);
}

// the password hash is salted with the phone, so a new phone needs a new password
OpResult Accounts::updateDriver(int driverId, const DriverInfo& info, int areaCount) {
    Driver* d = findDriver(driverId);
    if (d == NULL) return errorResult(404, "DRIVER_NOT_FOUND", "No driver with id " + to_string(driverId));
    if (info.phone != d->phone && info.password.empty()) {
        return errorResult(400, "PASSWORD_REQUIRED", "Set a new password when changing the phone number");
    }
    RideType type;
    string plate;
    string cnic;
    OpResult check = checkDriverInfo(info, areaCount, driverId, false, type, plate, cnic);
    if (!check.ok) return check;
    if (type != d->type && d->rideId != -1) return errorResult(409, "ON_TRIP", "Vehicle type can't change during a ride");
    phoneIndex.erase(d->phone);
    phoneIndex.insert(info.phone, -driverId);
    plateIndex.erase(d->plate);
    plateIndex.insert(plate, driverId);
    d->name = info.name;
    d->phone = info.phone;
    if (!info.password.empty()) d->passwordHash = hashPassword(info.phone, info.password);
    d->type = type;
    d->plate = plate;
    d->homeArea = info.homeArea;
    d->cnic = cnic;
    d->vehicleModel = info.vehicleModel;
    d->vehicleColor = info.vehicleColor;
    saveDrivers();
    return okResult(driverId, d->name + " updated");
}

static bool onRide(const Driver& d) {
    return d.status == DriverStatus::TO_PICKUP || d.status == DriverStatus::AT_PICKUP || d.status == DriverStatus::ON_TRIP;
}

// a suspended driver is forced offline; his open bids are skipped from then on (lazy deletion)
OpResult Accounts::setSuspended(int driverId, bool suspended) {
    Driver* d = findDriver(driverId);
    if (d == NULL) return errorResult(404, "DRIVER_NOT_FOUND", "No driver with id " + to_string(driverId));
    if (suspended) {
        if (d->status == DriverStatus::PENDING || d->status == DriverStatus::REJECTED) {
            return errorResult(409, "NOT_APPROVED", d->name + " is not an approved driver");
        }
        if (onRide(*d)) return errorResult(409, "ON_TRIP", d->name + " is on a trip, try again after it ends");
        if (d->status == DriverStatus::SUSPENDED) return okResult(driverId, d->name + " is already suspended");
        d->status = DriverStatus::SUSPENDED;
        notify(*d, "Your account was suspended by the admin.");
    } else {
        if (d->status != DriverStatus::SUSPENDED) return errorResult(409, "NOT_SUSPENDED", d->name + " is not suspended");
        d->status = DriverStatus::OFFLINE;
        notify(*d, "Your account is active again. You can go online.");
    }
    saveDrivers();
    return okResult(driverId, d->name + (suspended ? " suspended" : " is active again"));
}

// O(1): the last driver moves into the free slot and his hash entry is updated
OpResult Accounts::deleteDriver(int driverId, DSTrace& trace) {
    int slot = -1;
    if (!driverIndex.find(driverId, slot)) return errorResult(404, "DRIVER_NOT_FOUND", "No driver with id " + to_string(driverId));
    Driver* d = drivers[slot];
    if (onRide(*d)) return errorResult(409, "ON_TRIP", d->name + " is on an active trip and can't be deleted");
    string name = d->name;
    phoneIndex.erase(d->phone);
    plateIndex.erase(d->plate);
    driverIndex.erase(driverId);
    pending.removeById(driverId);
    if (d->ratingCount > 0) ratings.remove(d->rating, d->id);
    numDrivers--;
    if (slot != numDrivers) {
        drivers[slot] = drivers[numDrivers];
        driverIndex.insert(drivers[slot]->id, slot);
    }
    delete d;
    trace.add("HashTable", "erase", "O(1) avg", name + " removed from the id, phone and plate tables");
    saveDrivers();
    return okResult(driverId, name + " deleted");
}

OpResult Accounts::updateRider(int riderId, string name, string phone, string password) {
    Rider* r = findRider(riderId);
    if (r == NULL) return errorResult(404, "RIDER_NOT_FOUND", "No rider with id " + to_string(riderId));
    if (phone != r->phone && password.empty()) {
        return errorResult(400, "PASSWORD_REQUIRED", "Set a new password when changing the phone number");
    }
    OpResult check = checkCommonFields(name, phone, password, riderId, false);
    if (!check.ok) return check;
    phoneIndex.erase(r->phone);
    phoneIndex.insert(phone, riderId);
    r->name = name;
    r->phone = phone;
    if (!password.empty()) r->passwordHash = hashPassword(phone, password);
    saveRiders();
    return okResult(riderId, r->name + " updated");
}

OpResult Accounts::setRiderBlocked(int riderId, bool blocked) {
    Rider* r = findRider(riderId);
    if (r == NULL) return errorResult(404, "RIDER_NOT_FOUND", "No rider with id " + to_string(riderId));
    if (blocked && r->activeRideId != -1) return errorResult(409, "ACTIVE_RIDE", r->name + " has an active ride, try again after it ends");
    r->blocked = blocked;
    saveRiders();
    return okResult(riderId, r->name + (blocked ? " blocked" : " unblocked"));
}

OpResult Accounts::deleteRider(int riderId, DSTrace& trace) {
    int slot = -1;
    if (!riderIndex.find(riderId, slot)) return errorResult(404, "RIDER_NOT_FOUND", "No rider with id " + to_string(riderId));
    Rider* r = riders[slot];
    if (r->activeRideId != -1) return errorResult(409, "ACTIVE_RIDE", r->name + " has an active ride and can't be deleted");
    string name = r->name;
    phoneIndex.erase(r->phone);
    riderIndex.erase(riderId);
    numRiders--;
    if (slot != numRiders) {
        riders[slot] = riders[numRiders];
        riderIndex.insert(riders[slot]->id, slot);
    }
    delete r;
    trace.add("HashTable", "erase", "O(1) avg", name + " removed from the id and phone tables");
    saveRiders();
    return okResult(riderId, name + " deleted");
}

OpResult Accounts::login(string phone, string password, string& token, Role& role, int& userId) {
    if (phone.empty() || password.empty()) return errorResult(400, "MISSING_FIELD", "Phone and password are required");
    if (phone == ADMIN_PHONE) {
        if (password != adminPassword) return errorResult(401, "INVALID_LOGIN", "Wrong phone number or password");
        role = Role::ADMIN;
        userId = 0;
    } else {
        int key = 0;
        if (!phoneIndex.find(phone, key)) return errorResult(401, "INVALID_LOGIN", "Wrong phone number or password");
        string stored = key > 0 ? findRider(key)->passwordHash : findDriver(-key)->passwordHash;
        if (stored != hashPassword(phone, password)) return errorResult(401, "INVALID_LOGIN", "Wrong phone number or password");
        if (key > 0 && findRider(key)->blocked) return errorResult(403, "BLOCKED", "Your account has been blocked by the admin");
        role = key > 0 ? Role::RIDER : Role::DRIVER;
        userId = key > 0 ? key : -key;
    }
    token = newToken(role);
    sessionUser.insert(token, userId);
    sessionSeen.insert(token, (int)(epochSeconds() % 1000000000));
    return okResult(userId, "Logged in");
}

void Accounts::logout(string token) {
    sessionUser.erase(token);
    sessionSeen.erase(token);
}

SessionCheck Accounts::checkSession(string token, Role& role, int& userId) {
    int id = 0;
    if (token.size() < 3 || !sessionUser.find(token, id)) return SessionCheck::MISSING;
    int now = (int)(epochSeconds() % 1000000000);
    if (now - sessionSeen.get(token) > SESSION_IDLE_SECONDS) {
        logout(token);
        return SessionCheck::EXPIRED;
    }
    role = Role::RIDER;
    if (token[0] == 'D') role = Role::DRIVER;
    if (token[0] == 'A') role = Role::ADMIN;
    // a deleted or blocked account loses its sessions
    bool gone = (role == Role::RIDER && (findRider(id) == NULL || findRider(id)->blocked)) ||
                (role == Role::DRIVER && findDriver(id) == NULL);
    if (gone) {
        logout(token);
        return SessionCheck::MISSING;
    }
    sessionSeen.insert(token, now);
    userId = id;
    return SessionCheck::OK;
}

OpResult Accounts::approveDriver(int driverId, DSTrace& trace) {
    Driver* d = findDriver(driverId);
    trace.add("HashTable", "find", "O(1) avg", "driver #" + to_string(driverId) + (d != NULL ? " found" : " not found"));
    if (d == NULL) return errorResult(404, "DRIVER_NOT_FOUND", "No driver with id " + to_string(driverId));
    if (d->status != DriverStatus::PENDING) {
        return errorResult(409, "NOT_PENDING", d->name + " is not waiting for approval (" + driverStatusName(d->status) + ")");
    }
    pending.removeById(driverId);
    trace.add("LinkedQueue", "removeById", "O(n)", d->name + " left the approval queue");
    d->status = DriverStatus::OFFLINE;
    notify(*d, "Your account was approved. You can go online now.");
    saveDrivers();
    return okResult(driverId, d->name + " approved");
}

OpResult Accounts::rejectDriver(int driverId, string reason, DSTrace& trace) {
    Driver* d = findDriver(driverId);
    trace.add("HashTable", "find", "O(1) avg", "driver #" + to_string(driverId) + (d != NULL ? " found" : " not found"));
    if (d == NULL) return errorResult(404, "DRIVER_NOT_FOUND", "No driver with id " + to_string(driverId));
    if (d->status != DriverStatus::PENDING) {
        return errorResult(409, "NOT_PENDING", d->name + " is not waiting for approval (" + driverStatusName(d->status) + ")");
    }
    bool blank = true;
    for (int i = 0; i < (int)reason.size(); i++) {
        if (reason[i] != ' ') blank = false;
    }
    if (blank) return errorResult(400, "MISSING_FIELD", "Please give a reason");
    if (reason.size() > 120) return errorResult(400, "INVALID_REASON", "Reason is too long");
    pending.removeById(driverId);
    trace.add("LinkedQueue", "removeById", "O(n)", d->name + " left the approval queue");
    d->status = DriverStatus::REJECTED;
    d->rejectReason = reason;
    notify(*d, "Your registration was rejected: " + reason);
    saveDrivers();
    return okResult(driverId, d->name + " rejected");
}

void Accounts::addRating(Driver& d, int stars, DSTrace& trace) {
    int oldRating = d.rating;
    ratings.clearLastRotations();
    if (d.ratingCount > 0) ratings.remove(d.rating, d.id);
    d.ratingSum += stars;
    d.ratingCount++;
    d.rating = (int)round(d.ratingSum / d.ratingCount * 100.0);
    ratings.insert(d.rating, d.id);
    string before = oldRating > 0 ? DSTrace::num(oldRating / 100.0, 2) : "new";
    trace.add("AVLTree", "delete+insert", "O(log n)",
              d.name + " rated " + to_string(stars) + "★: " + before + " → " + DSTrace::num(d.rating / 100.0, 2));
    for (int i = 0; i < ratings.lastRotationCount(); i++) trace.add("AVLTree", "rotate", "O(1)", ratings.lastRotation(i));
    saveDrivers();
}

void Accounts::addRiderRating(Rider& r, int stars, DSTrace& trace) {
    r.ratingSum += stars;
    r.ratingCount++;
    trace.add("HashTable", "find", "O(1) avg",
              r.name + " rated " + to_string(stars) + "★ by the driver, now " + DSTrace::num(r.ratingSum / r.ratingCount, 2));
    saveRiders();
}

void Accounts::notify(Driver& d, string text) {
    if (numNotes == noteCapacity) {
        string* biggerTexts = new string[noteCapacity * 2];
        long long* biggerTimes = new long long[noteCapacity * 2];
        for (int i = 0; i < numNotes; i++) {
            biggerTexts[i] = noteTexts[i];
            biggerTimes[i] = noteTimes[i];
        }
        delete[] noteTexts;
        delete[] noteTimes;
        noteTexts = biggerTexts;
        noteTimes = biggerTimes;
        noteCapacity = noteCapacity * 2;
    }
    noteTexts[numNotes] = text;
    noteTimes[numNotes] = epochSeconds();
    d.notifications.pushFront(numNotes);
    numNotes++;
}

void Accounts::saveRiders() {
    json list = json::array();
    for (int i = 0; i < numRiders; i++) {
        Rider* r = riders[i];
        json row;
        row["id"] = r->id;
        row["name"] = r->name;
        row["phone"] = r->phone;
        row["passwordHash"] = r->passwordHash;
        row["ratingSum"] = r->ratingSum;
        row["ratingCount"] = r->ratingCount;
        row["cancelCount"] = r->cancelCount;
        row["blocked"] = r->blocked;
        row["isDemo"] = r->isDemo;
        row["createdAt"] = r->createdAt;
        list.push_back(row);
    }
    Storage::writeJson(dataFolder + "users.json", list);
}

// active statuses are not saved: after a restart every approved driver starts OFFLINE
void Accounts::saveDrivers() {
    json list = json::array();
    for (int i = 0; i < numDrivers; i++) {
        Driver* d = drivers[i];
        DriverStatus saved = d->status;
        if (saved != DriverStatus::PENDING && saved != DriverStatus::REJECTED && saved != DriverStatus::SUSPENDED) {
            saved = DriverStatus::OFFLINE;
        }
        json row;
        row["id"] = d->id;
        row["name"] = d->name;
        row["phone"] = d->phone;
        row["passwordHash"] = d->passwordHash;
        row["type"] = rideTypeName(d->type);
        row["plate"] = d->plate;
        row["homeArea"] = d->homeArea;
        row["cnic"] = d->cnic;
        row["vehicleModel"] = d->vehicleModel;
        row["vehicleColor"] = d->vehicleColor;
        row["rejectReason"] = d->rejectReason;
        row["status"] = driverStatusName(saved);
        row["ratingSum"] = d->ratingSum;
        row["ratingCount"] = d->ratingCount;
        row["earnings"] = d->earnings;
        row["trips"] = d->trips;
        row["cancelCount"] = d->cancelCount;
        row["isDemo"] = d->isDemo;
        row["createdAt"] = d->createdAt;
        list.push_back(row);
    }
    Storage::writeJson(dataFolder + "drivers.json", list);
}

void Accounts::load(string& log) {
    clear();
    loadRiders(log);
    loadDrivers(log);
}

void Accounts::loadRiders(string& log) {
    string warning;
    json list = Storage::readArray(dataFolder + "users.json", warning);
    if (!warning.empty()) log += warning + "\n";
    for (int i = 0; i < (int)list.size(); i++) {
        json row = list[i];
        if (!row.is_object() || !row.contains("id") || !row["id"].is_number_integer() || !row.contains("name") ||
            !row["name"].is_string() || !row.contains("phone") || !row["phone"].is_string() ||
            !row.contains("passwordHash") || !row["passwordHash"].is_string()) {
            log += "users.json: skipped record " + to_string(i) + " (missing fields)\n";
            continue;
        }
        int id = row["id"].get<int>();
        string phone = row["phone"].get<string>();
        if (id <= 0 || riderIndex.contains(id) || phoneIndex.contains(phone)) {
            log += "users.json: skipped record " + to_string(i) + " (bad or duplicate id/phone)\n";
            continue;
        }
        Rider* r = new Rider;
        r->id = id;
        r->name = row["name"].get<string>();
        r->phone = phone;
        r->passwordHash = row["passwordHash"].get<string>();
        r->activeRideId = -1;
        r->ratingSum = row.contains("ratingSum") && row["ratingSum"].is_number() ? row["ratingSum"].get<double>() : 0;
        r->ratingCount = row.contains("ratingCount") && row["ratingCount"].is_number_integer() ? row["ratingCount"].get<int>() : 0;
        if (r->ratingCount < 0) r->ratingCount = 0;
        r->cancelCount = row.contains("cancelCount") && row["cancelCount"].is_number_integer() ? row["cancelCount"].get<int>() : 0;
        r->blocked = row.contains("blocked") && row["blocked"].is_boolean() && row["blocked"].get<bool>();
        r->isDemo = row.contains("isDemo") && row["isDemo"].is_boolean() && row["isDemo"].get<bool>();
        r->createdAt = row.contains("createdAt") && row["createdAt"].is_number_integer() ? row["createdAt"].get<long long>() : 0;
        addRiderRecord(r);
    }
}

void Accounts::loadDrivers(string& log) {
    string warning;
    json list = Storage::readArray(dataFolder + "drivers.json", warning);
    if (!warning.empty()) log += warning + "\n";
    for (int i = 0; i < (int)list.size(); i++) {
        json row = list[i];
        string fields[6] = {"name", "phone", "passwordHash", "type", "plate", "status"};
        bool ok = row.is_object() && row.contains("id") && row["id"].is_number_integer() && row.contains("homeArea") &&
                  row["homeArea"].is_number_integer();
        for (int f = 0; f < 6 && ok; f++) {
            if (!row.contains(fields[f]) || !row[fields[f]].is_string()) ok = false;
        }
        RideType type = RideType::MINI;
        DriverStatus status = DriverStatus::OFFLINE;
        if (ok && (!parseRideType(row["type"].get<string>(), type) || !parseDriverStatus(row["status"].get<string>(), status))) {
            ok = false;
        }
        if (!ok) {
            log += "drivers.json: skipped record " + to_string(i) + " (missing or bad fields)\n";
            continue;
        }
        int id = row["id"].get<int>();
        string phone = row["phone"].get<string>();
        string plate = normalizePlate(row["plate"].get<string>());
        if (id <= 0 || driverIndex.contains(id) || phoneIndex.contains(phone) || plateIndex.contains(plate)) {
            log += "drivers.json: skipped record " + to_string(i) + " (bad or duplicate id/phone/plate)\n";
            continue;
        }
        Driver* d = new Driver;
        d->id = id;
        d->name = row["name"].get<string>();
        d->phone = phone;
        d->passwordHash = row["passwordHash"].get<string>();
        d->type = type;
        d->plate = plate;
        d->homeArea = row["homeArea"].get<int>();
        d->cnic = row.contains("cnic") && row["cnic"].is_string() ? row["cnic"].get<string>() : "";
        d->vehicleModel = row.contains("vehicleModel") && row["vehicleModel"].is_string() ? row["vehicleModel"].get<string>() : "";
        d->vehicleColor = row.contains("vehicleColor") && row["vehicleColor"].is_string() ? row["vehicleColor"].get<string>() : "";
        d->rejectReason = row.contains("rejectReason") && row["rejectReason"].is_string() ? row["rejectReason"].get<string>() : "";
        if (status != DriverStatus::PENDING && status != DriverStatus::REJECTED && status != DriverStatus::SUSPENDED) {
            status = DriverStatus::OFFLINE;
        }
        d->status = status;
        d->areaId = d->homeArea;
        d->ratingSum = row.contains("ratingSum") && row["ratingSum"].is_number() ? row["ratingSum"].get<double>() : 0;
        d->ratingCount = row.contains("ratingCount") && row["ratingCount"].is_number_integer() ? row["ratingCount"].get<int>() : 0;
        if (d->ratingCount < 0) d->ratingCount = 0;
        d->rating = d->ratingCount > 0 ? (int)round(d->ratingSum / d->ratingCount * 100.0) : 0;
        d->earnings = row.contains("earnings") && row["earnings"].is_number() ? row["earnings"].get<double>() : 0;
        d->trips = row.contains("trips") && row["trips"].is_number_integer() ? row["trips"].get<int>() : 0;
        d->rideId = -1;
        d->cancelCount = row.contains("cancelCount") && row["cancelCount"].is_number_integer() ? row["cancelCount"].get<int>() : 0;
        d->motion.clear();
        d->reachedTarget = false;
        d->isDemo = row.contains("isDemo") && row["isDemo"].is_boolean() && row["isDemo"].get<bool>();
        d->createdAt = row.contains("createdAt") && row["createdAt"].is_number_integer() ? row["createdAt"].get<long long>() : 0;
        addDriverRecord(d);
    }
}

Rider* Accounts::findRider(int id) const {
    int slot = -1;
    if (!riderIndex.find(id, slot)) return NULL;
    return riders[slot];
}

Driver* Accounts::findDriver(int id) const {
    int slot = -1;
    if (!driverIndex.find(id, slot)) return NULL;
    return drivers[slot];
}

int Accounts::riderCount() const {
    return numRiders;
}

Rider* Accounts::riderAt(int i) const {
    return riders[i];
}

int Accounts::driverCount() const {
    return numDrivers;
}

Driver* Accounts::driverAt(int i) const {
    return drivers[i];
}

string Accounts::noteText(int index) const {
    if (index < 0 || index >= numNotes) return "";
    return noteTexts[index];
}

long long Accounts::noteTime(int index) const {
    if (index < 0 || index >= numNotes) return 0;
    return noteTimes[index];
}

const LinkedQueue& Accounts::pendingDrivers() const {
    return pending;
}

const AVLTree& Accounts::leaderboard() const {
    return ratings;
}

const HashTable& Accounts::phoneTable() const {
    return phoneIndex;
}

const HashTable& Accounts::plateTable() const {
    return plateIndex;
}

const HashTable& Accounts::sessionTable() const {
    return sessionUser;
}

const HashTable& Accounts::driverTable() const {
    return driverIndex;
}

const HashTable& Accounts::riderTable() const {
    return riderIndex;
}
