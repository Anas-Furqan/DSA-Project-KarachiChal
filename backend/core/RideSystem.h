#pragma once
#include <string>

#include "core/CityMap.h"
#include "core/DSTrace.h"
#include "core/Models.h"
#include "core/SurgeEngine.h"
#include "ds/MinHeap.h"

using namespace std;

// Owns the city map, the system clock and the event scheduler (MinHeap by time).
class RideSystem {
public:
    RideSystem();

    bool init(string mapFile, string& error);
    void advance(double realSeconds);
    double now() const;
    int getDemoSpeed() const;
    bool setDemoSpeed(int speed);

    CityMap& map();
    const CityMap& map() const;
    const MinHeap& events() const;
    const SurgeEngine& surge() const;

private:
    CityMap cityMap;
    MinHeap eventHeap;
    SurgeEngine surgeEngine;
    double clock;
    long long nextSeq;
    int demoSpeed;

    void handleEvent(const HeapItem& e);
};
