#include "core/RideSystem.h"

using namespace std;

RideSystem::RideSystem() {
    clock = 0;
    nextSeq = 0;
    demoSpeed = 10;
}

bool RideSystem::init(string mapFile, string& error) {
    if (!cityMap.loadFromFile(mapFile, error)) return false;
    surgeEngine.reset(cityMap.areaCount());
    return true;
}

void RideSystem::advance(double realSeconds) {
    if (realSeconds <= 0) return;
    double target = clock + realSeconds;
    HeapItem e;
    while (eventHeap.peek(e) && e.key <= target) {
        eventHeap.popMin(e);
        if (e.key > clock) clock = e.key;
        handleEvent(e);
    }
    clock = target;
}

void RideSystem::handleEvent(const HeapItem& e) {
    if (e.type < 0) return;
}

double RideSystem::now() const {
    return clock;
}

int RideSystem::getDemoSpeed() const {
    return demoSpeed;
}

bool RideSystem::setDemoSpeed(int speed) {
    if (speed < 1 || speed > 60) return false;
    demoSpeed = speed;
    return true;
}

CityMap& RideSystem::map() {
    return cityMap;
}

const CityMap& RideSystem::map() const {
    return cityMap;
}

const MinHeap& RideSystem::events() const {
    return eventHeap;
}

const SurgeEngine& RideSystem::surge() const {
    return surgeEngine;
}
