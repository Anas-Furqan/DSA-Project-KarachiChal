#pragma once
#include "json.hpp"

#include <string>

#include "core/RideSystem.h"

using namespace std;
using json = nlohmann::json;

json rideJson(const Ride& r, const RideSystem& sys);
json driverPublicJson(const Driver& d);
json driverLiveJson(const Driver& d, const RideSystem& sys);
json driverProfileJson(const Driver& d, const RideSystem& sys);
json riderJson(const Rider& r);
json historyJson(const LinkedList& history, const RideSystem& sys);
json bidJson(const Bid& b, const RideSystem& sys);
long long karachiDay(long long epoch);
