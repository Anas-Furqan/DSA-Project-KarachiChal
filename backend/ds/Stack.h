#pragma once
#include <string>

#include "ds/StepLog.h"

using namespace std;

// pseudo-code lines of the Stack entry in frontend/js/learn/catalog.js
const int STACK_LINE_PUSH = 2;
const int STACK_LINE_EMPTY = 4;
const int STACK_LINE_POP = 5;
const int STACK_LINE_RESTORE = 6;

// One admin road change, saved so it can be undone.
struct RoadChange {
    int roadId;
    double oldTraffic;
    bool oldBlocked;
    double newTraffic;
    bool newBlocked;
};

struct StackNode {
    RoadChange data;
    StackNode* next;
};

class Stack {
public:
    Stack();
    ~Stack();

    void push(RoadChange change);
    bool pop(RoadChange& out);
    bool peek(RoadChange& out) const;
    int size() const;
    bool isEmpty() const;
    StackNode* getTop() const;
    void clear();
    void setStepLog(StepLog* log);
    void record(int line, string text, int mark) const;
    string describe(const RoadChange& c) const;
private:
    StackNode* top;
    int count;
    StepLog* steps;
};
