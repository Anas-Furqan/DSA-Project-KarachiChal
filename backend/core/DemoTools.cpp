#include "core/RideSystem.h"

using namespace std;

const char* DEMO_NAMES[] = {"Ahmed", "Bilal", "Faisal", "Hamza", "Imran", "Junaid", "Kashif", "Usman", "Naveed", "Owais",
                            "Qasim", "Rizwan", "Salman", "Tariq", "Waqas", "Yasir", "Zeeshan", "Adeel", "Danish", "Fahad"};
const int DEMO_NAME_COUNT = 20;
const int MAX_DEMO_BATCH = 20;

// demo phones look like 0399xxxxxxx and are never typed by a real user
string RideSystem::freeDemoPhone() {
    while (true) {
        demoCounter++;
        string number = to_string(demoCounter);
        while (number.size() < 7) number = "0" + number;
        string phone = "0399" + number;
        if (!users.phoneTable().contains(phone)) return phone;
    }
}

// demo drivers are approved, online, and bid and drive by themselves
OpResult RideSystem::addDemoDrivers(int count, DSTrace& trace) {
    if (count < 1 || count > MAX_DEMO_BATCH) return errorResult(400, "INVALID_COUNT", "Count must be between 1 and 20");
    int added = 0;
    for (int i = 0; i < count; i++) {
        string phone = freeDemoPhone();
        string name = string(DEMO_NAMES[rng() % DEMO_NAME_COUNT]) + " (demo)";
        string type = rideTypeName((RideType)(rng() % RIDE_TYPE_COUNT));
        int area = (int)(rng() % (unsigned)cityMap.areaCount());
        OpResult reg = users.registerDriver(name, phone, "demo-pass", type, "DEMO-" + phone.substr(7), area,
                                            cityMap.areaCount(), true);
        if (!reg.ok) continue;
        users.approveDriver(reg.id, trace);
        goOnline(reg.id, area, trace);
        added++;
    }
    return okResult(added, to_string(added) + " demo drivers are online");
}

OpResult RideSystem::addDemoRides(int count, DSTrace& trace) {
    if (count < 1 || count > MAX_DEMO_BATCH) return errorResult(400, "INVALID_COUNT", "Count must be between 1 and 20");
    if (cityMap.areaCount() < 2) return errorResult(409, "NO_MAP", "The map needs at least two areas");
    int added = 0;
    for (int i = 0; i < count; i++) {
        OpResult reg = users.registerRider("Demo rider " + to_string(demoCounter + 1), freeDemoPhone(), "demo-pass", true);
        if (!reg.ok) continue;
        int pickup = (int)(rng() % (unsigned)cityMap.areaCount());
        int drop = (int)(rng() % (unsigned)(cityMap.areaCount() - 1));
        if (drop >= pickup) drop++;
        RideType type = (RideType)(rng() % RIDE_TYPE_COUNT);
        double km = 0;
        int estimate = estimateFare(pickup, drop, type, km, NULL);
        if (estimate > 0 && requestRide(reg.id, pickup, drop, type, estimate, trace).ok) added++;
    }
    return okResult(added, to_string(added) + " demo ride requests created");
}
