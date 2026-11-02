#include "core/HeapPicks.h"

using namespace std;

int pickNearest(const double dist[], const NearbyCandidate cands[], int count, double radiusKm, int ids[], double kms[],
                int maxCount, int& inRadius, StepLog* log) {
    MinHeap nearest;
    nearest.setStepLog(log);
    inRadius = 0;
    for (int i = 0; i < count; i++) {
        const NearbyCandidate& c = cands[i];
        double km = dist[c.areaId];
        string why = "";
        if (!c.free) {
            why = "is not free";
        } else if (!c.rightType) {
            why = "drives another ride type";
        } else if (km < 0) {
            why = "cannot be reached";
        } else if (km > radiusKm) {
            why = "is " + stepNum(km) + " km away, outside the " + stepNum(radiusKm) + " km radius";
        }
        if (!why.empty()) {
            if (log) nearest.record(HEAP_LINE_SKIP, log->nameOf(c.driverId) + " " + why + ", not pushed.", -1, -1);
            continue;
        }
        nearest.push(makeHeapItem(km, c.driverId, c.driverId));
        inRadius++;
    }
    int found = 0;
    HeapItem item;
    while (found < maxCount && nearest.popMin(item)) {
        ids[found] = item.value;
        kms[found] = item.key;
        found++;
    }
    if (log && !nearest.isEmpty()) {
        nearest.record(HEAP_LINE_RETURN, "Stop after the nearest " + to_string(found) + ". The rest stay in the heap and get no request.", -1, -1);
    }
    return found;
}

int popValidBids(const MinHeap& heap, const Bid bids[], const bool valid[], int bidCount, Bid out[], int maxCount, StepLog* log) {
    // pushing a valid heap's array in order never swaps, so the copy has the same array
    MinHeap copy;
    for (int i = 0; i < heap.size(); i++) copy.push(heap.itemAt(i));
    copy.setStepLog(log);
    if (log) copy.record(HEAP_LINE_TAKE, "Copy the bid heap (same array) and pop from the copy, so the ride's heap is not changed.", -1, -1);
    int count = 0;
    HeapItem item;
    while (count < maxCount && copy.popMin(item)) {
        int index = -1;
        for (int i = 0; i < bidCount; i++) {
            if (bids[i].driverId == item.value) index = i;
        }
        string why = "";
        if (index == -1) {
            why = "has no bid";
        } else if (bids[index].version != item.version) {
            why = "is an old version of this bid (stale)";
        } else if (!valid[index]) {
            why = "is no longer valid (driver busy or offline, or the bid expired)";
        }
        if (!why.empty()) {
            if (log) copy.record(HEAP_LINE_SKIP, copy.describe(item) + " " + why + ", skipped.", -1, -1);
            continue;
        }
        out[count] = bids[index];
        count++;
        if (log) copy.record(HEAP_LINE_RETURN, copy.describe(item) + " is valid: offer #" + to_string(count) + " in the rider's list.", -1, -1);
    }
    return count;
}
