#pragma once
#include <random>
#include <string>

#include "core/DSTrace.h"
#include "core/Models.h"
#include "ds/AVLTree.h"
#include "ds/HashTable.h"
#include "ds/LinkedQueue.h"

using namespace std;

const int SESSION_IDLE_SECONDS = 12 * 3600;
const int MIN_PASSWORD_LENGTH = 6;
const int MAX_NAME_LENGTH = 40;

enum class SessionCheck { OK, MISSING, EXPIRED };

// Riders, drivers, logins and the driver approval queue.
class Accounts {
public:
    Accounts();
    ~Accounts();

    void setDataFolder(string folder);
    void setAdminPassword(string password);
    void load(string& log);
    void saveRiders();
    void saveDrivers();
    void clear();
    void resetRideStats();

    OpResult registerRider(string name, string phone, string password, bool isDemo);
    OpResult registerDriver(string name, string phone, string password, string typeText, string plate, int homeArea,
                            int areaCount, bool isDemo);
    OpResult createDriver(const DriverInfo& info, int areaCount, bool isDemo, bool approved);
    OpResult updateDriver(int driverId, const DriverInfo& info, int areaCount);
    OpResult setSuspended(int driverId, bool suspended);
    OpResult deleteDriver(int driverId, DSTrace& trace);
    OpResult updateRider(int riderId, string name, string phone, string password);
    OpResult setRiderBlocked(int riderId, bool blocked);
    OpResult deleteRider(int riderId, DSTrace& trace);
    OpResult login(string phone, string password, string& token, Role& role, int& userId);
    void logout(string token);
    SessionCheck checkSession(string token, Role& role, int& userId);

    OpResult approveDriver(int driverId, DSTrace& trace);
    OpResult rejectDriver(int driverId, string reason, DSTrace& trace);
    void addRating(Driver& d, int stars, DSTrace& trace);
    void addRiderRating(Rider& r, int stars, DSTrace& trace);
    void notify(Driver& d, string text);

    Rider* findRider(int id) const;
    Driver* findDriver(int id) const;
    int riderCount() const;
    Rider* riderAt(int i) const;
    int driverCount() const;
    Driver* driverAt(int i) const;
    string noteText(int index) const;
    long long noteTime(int index) const;

    const LinkedQueue& pendingDrivers() const;
    const AVLTree& leaderboard() const;
    const HashTable& phoneTable() const;
    const HashTable& plateTable() const;
    const HashTable& sessionTable() const;
    const HashTable& driverTable() const;
    const HashTable& riderTable() const;

    static string hashPassword(string phone, string password);
    static string normalizePlate(string plate);

private:
    string dataFolder;
    string adminPassword;
    Rider** riders;
    int numRiders;
    int riderCapacity;
    Driver** drivers;
    int numDrivers;
    int driverCapacity;
    int nextRiderId;
    int nextDriverId;

    HashTable riderIndex;
    HashTable driverIndex;
    HashTable phoneIndex;
    HashTable plateIndex;
    HashTable sessionUser;
    HashTable sessionSeen;
    LinkedQueue pending;
    AVLTree ratings;

    string* noteTexts;
    long long* noteTimes;
    int numNotes;
    int noteCapacity;
    mt19937 rng;

    void addRiderRecord(Rider* r);
    void addDriverRecord(Driver* d);
    void loadRiders(string& log);
    void loadDrivers(string& log);
    string newToken(Role role);
    OpResult checkCommonFields(string name, string phone, string password, int ownKey, bool passwordRequired);
    OpResult checkDriverInfo(const DriverInfo& info, int areaCount, int excludeId, bool passwordRequired, RideType& type,
                             string& plate, string& cnic);
};
