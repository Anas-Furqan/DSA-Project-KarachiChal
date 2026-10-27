#pragma once

using namespace std;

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

private:
    StackNode* top;
    int count;
};
