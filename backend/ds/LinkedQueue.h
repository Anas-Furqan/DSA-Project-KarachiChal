#pragma once
#include <string>

#include "ds/StepLog.h"

using namespace std;

// pseudo-code lines of the queue entries in frontend/js/learn/catalog.js
const int QUEUE_LINE_NEW = 1;
const int QUEUE_LINE_REAR = 3;
const int QUEUE_LINE_DEQUEUE = 4;
const int QUEUE_LINE_EMPTY = 5;
const int QUEUE_LINE_WALK = 6;
const int QUEUE_LINE_UNLINK = 7;

struct QueueNode {
    int value;
    QueueNode* next;
};

class LinkedQueue {
public:
    LinkedQueue();
    ~LinkedQueue();

    void enqueue(int value);
    bool dequeue(int& out);
    bool peekFront(int& out) const;
    bool removeById(int value);
    bool contains(int value) const;
    int size() const;
    bool isEmpty() const;
    QueueNode* getFront() const;
    void clear();
    void setStepLog(StepLog* log);
    void record(int line, string text, int mark) const;
private:
    QueueNode* front;
    QueueNode* rear;
    int count;
    StepLog* steps;
    string nameOf(int value) const;
};
