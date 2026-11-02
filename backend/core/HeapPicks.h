#pragma once
#include "core/Models.h"
#include "ds/MinHeap.h"
#include "ds/StepLog.h"

using namespace std;

// What the nearby search needs to know about one driver.
struct NearbyCandidate {
    int driverId;
    int areaId;
    bool free;
    bool rightType;
};

// Every free driver of the right type within the radius goes into a min-heap by distance
// (ties: lower id); the nearest maxCount are popped. dist[] comes from one Dijkstra run.
int pickNearest(const double dist[], const NearbyCandidate cands[], int count, double radiusKm, int ids[], double kms[],
                int maxCount, int& inRadius, StepLog* log);

// Pops a copy of a ride's bid heap: cheapest first, then lowest ETA. Entries for an older
// version of a bid, and bids that are no longer valid, are skipped (lazy deletion).
int popValidBids(const MinHeap& heap, const Bid bids[], const bool valid[], int bidCount, Bid out[], int maxCount, StepLog* log);
