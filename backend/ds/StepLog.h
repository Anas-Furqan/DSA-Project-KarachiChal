#pragma once
#include <string>

using namespace std;

const int MAX_LEARN_STEPS = 400;
const int MAX_STEP_NAMES = 128;

// One box of the picture at a step. What a, b and c mean depends on the structure
// (for a heap: a = value, b = order; for a tree: a = left cell, b = right cell, c = balance).
struct StepCell {
    string label;
    string note;
    int a;
    int b;
    int c;
};

// One dry-run step: the pseudo-code line, one sentence, up to two marked cells and the picture.
struct LearnStep {
    int line;
    string text;
    int mark1;
    int mark2;
    StepCell* cells;
    int cellCount;
    int cellCapacity;
    LearnStep* next;
};

// Steps for Learning Mode, kept in a linked list. A structure records into it when it is given one.
class StepLog {
public:
    StepLog();
    ~StepLog();
    void begin(int line, string text, int mark1, int mark2, int cellCapacity);
    void cell(string label, string note, int a, int b, int c);
    int size() const;
    bool isFull() const;
    LearnStep* getHead() const;
    void clear();

    // optional labels used by the structures when they draw themselves
    string keyPrefix;
    string keySuffix;
    void setName(int value, string name);
    string nameOf(int value) const;

private:
    LearnStep* head;
    LearnStep* tail;
    int count;
    int nameValues[MAX_STEP_NAMES];
    string names[MAX_STEP_NAMES];
    int nameCount;
};

string stepNum(double x);
