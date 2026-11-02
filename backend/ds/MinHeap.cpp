#include "ds/MinHeap.h"

using namespace std;

HeapItem makeHeapItem(double key, long long order, int value) {
    HeapItem item;
    item.key = key;
    item.order = order;
    item.value = value;
    item.type = 0;
    item.version = 0;
    item.extra = 0;
    return item;
}

MinHeap::MinHeap() {
    capacity = 16;
    count = 0;
    data = new HeapItem[capacity];
    steps = NULL;
}

MinHeap::~MinHeap() {
    delete[] data;
}

bool MinHeap::isLess(const HeapItem& a, const HeapItem& b) const {
    if (a.key != b.key) return a.key < b.key;
    return a.order < b.order;
}

void MinHeap::swapItems(int i, int j) {
    HeapItem temp = data[i];
    data[i] = data[j];
    data[j] = temp;
}

void MinHeap::grow() {
    int newCapacity = capacity * 2;
    HeapItem* bigger = new HeapItem[newCapacity];
    for (int i = 0; i < count; i++) bigger[i] = data[i];
    delete[] data;
    data = bigger;
    capacity = newCapacity;
}

void MinHeap::siftUp(int i) {
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (!isLess(data[i], data[parent])) {
            if (steps) record(HEAP_LINE_STAYS, describe(data[i]) + " is not smaller than its parent " + describe(data[parent]) + ", it stays.", i, parent);
            return;
        }
        swapItems(i, parent);
        if (steps) record(HEAP_LINE_SWAP_UP, describe(data[parent]) + " is smaller than its parent, swap them.", parent, i);
        i = parent;
    }
    if (steps) record(HEAP_LINE_STAYS, describe(data[0]) + " reached the root.", 0, -1);
}

void MinHeap::siftDown(int i) {
    while (true) {
        int left = 2 * i + 1;
        int right = 2 * i + 2;
        int smallest = i;
        if (left < count && isLess(data[left], data[smallest])) smallest = left;
        if (right < count && isLess(data[right], data[smallest])) smallest = right;
        if (smallest == i) {
            if (steps) {
                string text = left < count ? describe(data[i]) + " is not bigger than its children, stop." : describe(data[i]) + " has no children, stop.";
                record(HEAP_LINE_STOP, text, i, -1);
            }
            return;
        }
        swapItems(i, smallest);
        if (steps) record(HEAP_LINE_SWAP_DOWN, describe(data[smallest]) + " is bigger than its smaller child " + describe(data[i]) + ", swap them.", smallest, i);
        i = smallest;
    }
}

void MinHeap::push(HeapItem item) {
    if (count == capacity) grow();
    data[count] = item;
    count++;
    if (steps) record(HEAP_LINE_PUT, "push " + describe(item) + ": put it at the end, index " + to_string(count - 1) + ".", count - 1, -1);
    siftUp(count - 1);
}

bool MinHeap::popMin(HeapItem& out) {
    if (count == 0) return false;
    out = data[0];
    count--;
    if (count > 0) {
        data[0] = data[count];
        if (steps) record(HEAP_LINE_TAKE, "popMin takes " + describe(out) + " from the root and moves the last item " + describe(data[0]) + " to the root.", 0, -1);
        siftDown(0);
    } else if (steps) {
        record(HEAP_LINE_TAKE, "popMin takes " + describe(out) + ", the heap is now empty.", -1, -1);
    }
    if (steps) record(HEAP_LINE_RETURN, "popMin returns " + describe(out) + ".", -1, -1);
    return true;
}

bool MinHeap::peek(HeapItem& out) const {
    if (count == 0) return false;
    out = data[0];
    return true;
}

bool MinHeap::isEmpty() const {
    return count == 0;
}

int MinHeap::size() const {
    return count;
}

HeapItem MinHeap::itemAt(int i) const {
    return data[i];
}

void MinHeap::clear() {
    count = 0;
}

void MinHeap::setStepLog(StepLog* log) {
    steps = log;
}

// "Rs 650 (Bilal)" with the step log's prefix, suffix and names
string MinHeap::describe(const HeapItem& item) const {
    if (steps == NULL) return stepNum(item.key);
    string text = steps->keyPrefix + stepNum(item.key) + steps->keySuffix;
    string name = steps->nameOf(item.value);
    return name.empty() ? text : text + " (" + name + ")";
}

// a picture of the array: label = key, note = name, a = value, b = order, c = version
void MinHeap::record(int line, string text, int mark1, int mark2) const {
    if (steps == NULL) return;
    steps->begin(line, text, mark1, mark2, count);
    for (int i = 0; i < count; i++) {
        steps->cell(steps->keyPrefix + stepNum(data[i].key) + steps->keySuffix, steps->nameOf(data[i].value), data[i].value,
                    (int)data[i].order, data[i].version);
    }
}

bool MinHeap::isValidHeap() const {
    for (int i = 1; i < count; i++) {
        if (isLess(data[i], data[(i - 1) / 2])) return false;
    }
    return true;
}
