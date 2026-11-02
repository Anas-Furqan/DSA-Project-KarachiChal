#pragma once
#include <string>

#include "ds/StepLog.h"

using namespace std;

// Dijkstra: key = distance, value = node. Events: key = time, value = ride id, type = event type,
// extra = driver id. Bids: key = price, order = ETA, value = driver id.
struct HeapItem {
    double key;
    long long order;
    int value;
    int type;
    int version;
    int extra;
};

HeapItem makeHeapItem(double key, long long order, int value);

// pseudo-code lines of the heap entries in frontend/js/learn/catalog.js
const int HEAP_LINE_PUT = 1;
const int HEAP_LINE_STAYS = 2;
const int HEAP_LINE_SWAP_UP = 3;
const int HEAP_LINE_TAKE = 4;
const int HEAP_LINE_SWAP_DOWN = 7;
const int HEAP_LINE_STOP = 8;
const int HEAP_LINE_RETURN = 9;
const int HEAP_LINE_SKIP = 10;

class MinHeap {
public:
    MinHeap();
    ~MinHeap();

    void push(HeapItem item);
    bool popMin(HeapItem& out);
    bool peek(HeapItem& out) const;
    bool isEmpty() const;
    int size() const;
    HeapItem itemAt(int i) const;
    void clear();
    bool isValidHeap() const;
    void setStepLog(StepLog* log);
    string describe(const HeapItem& item) const;
    void record(int line, string text, int mark1, int mark2) const;

private:
    HeapItem* data;
    int count;
    int capacity;
    StepLog* steps;

    bool isLess(const HeapItem& a, const HeapItem& b) const;
    void swapItems(int i, int j);
    void grow();
    void siftUp(int i);
    void siftDown(int i);
};
