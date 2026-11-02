#include "ds/StepLog.h"

#include <cmath>
#include <sstream>

using namespace std;

// 3 -> "3", 2.5 -> "2.5", 13.25 -> "13.3"
string stepNum(double x) {
    double rounded = round(x * 10) / 10;
    ostringstream out;
    if (rounded == floor(rounded)) {
        out << (long long)rounded;
    } else {
        out.setf(ios::fixed);
        out.precision(1);
        out << rounded;
    }
    return out.str();
}

StepLog::StepLog() {
    head = NULL;
    tail = NULL;
    count = 0;
    nameCount = 0;
}

StepLog::~StepLog() {
    clear();
}

void StepLog::begin(int line, string text, int mark1, int mark2, int cellCapacity) {
    if (isFull()) return;
    LearnStep* s = new LearnStep;
    s->line = line;
    s->text = text;
    s->mark1 = mark1;
    s->mark2 = mark2;
    s->cellCapacity = cellCapacity > 0 ? cellCapacity : 1;
    s->cells = new StepCell[s->cellCapacity];
    s->cellCount = 0;
    s->next = NULL;
    if (tail == NULL) {
        head = s;
    } else {
        tail->next = s;
    }
    tail = s;
    count++;
}

// adds a cell to the newest step; ignored when that step is full
void StepLog::cell(string label, string note, int a, int b, int c) {
    if (tail == NULL || tail->cellCount >= tail->cellCapacity) return;
    StepCell& x = tail->cells[tail->cellCount];
    x.label = label;
    x.note = note;
    x.a = a;
    x.b = b;
    x.c = c;
    tail->cellCount++;
}

int StepLog::size() const {
    return count;
}

bool StepLog::isFull() const {
    return count >= MAX_LEARN_STEPS;
}

LearnStep* StepLog::getHead() const {
    return head;
}

void StepLog::clear() {
    while (head != NULL) {
        LearnStep* next = head->next;
        delete[] head->cells;
        delete head;
        head = next;
    }
    tail = NULL;
    count = 0;
}

void StepLog::setName(int value, string name) {
    for (int i = 0; i < nameCount; i++) {
        if (nameValues[i] == value) {
            names[i] = name;
            return;
        }
    }
    if (nameCount == MAX_STEP_NAMES) return;
    nameValues[nameCount] = value;
    names[nameCount] = name;
    nameCount++;
}

string StepLog::nameOf(int value) const {
    for (int i = 0; i < nameCount; i++) {
        if (nameValues[i] == value) return names[i];
    }
    return "";
}
