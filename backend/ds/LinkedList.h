#pragma once
#include <string>

#include "ds/StepLog.h"

using namespace std;

// pseudo-code lines of the Linked List entry in frontend/js/learn/catalog.js
const int LIST_LINE_HEAD = 4;
const int LIST_LINE_VISIT = 6;

struct ListNode {
    int value;
    ListNode* next;
};

class LinkedList {
public:
    LinkedList();
    ~LinkedList();

    void pushFront(int value);
    bool popFront(int& out);
    bool remove(int value);
    bool contains(int value) const;
    int size() const;
    bool isEmpty() const;
    ListNode* getHead() const;
    void clear();
    void setStepLog(StepLog* log);
    // walks head to tail; with a step log every visit is recorded
    int traverse(int out[], int maxCount) const;
private:
    ListNode* head;
    int count;
    StepLog* steps;
    string nameOf(int value) const;
    void record(int line, string text, int mark) const;
};
