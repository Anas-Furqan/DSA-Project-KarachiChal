#include "ds/Stack.h"
#include <cstddef>

using namespace std;

Stack::Stack() {
    top = NULL;
    count = 0;
    steps = NULL;
}

Stack::~Stack() {
    clear();
}

void Stack::push(RoadChange change) {
    StackNode* node = new StackNode;
    node->data = change;
    node->next = top;
    top = node;
    count++;
    if (steps) record(STACK_LINE_PUSH, "push " + describe(change) + ": the new node points to the old top and becomes the top.", 0);
}

bool Stack::pop(RoadChange& out) {
    if (top == NULL) {
        if (steps) record(STACK_LINE_EMPTY, "pop: top is null, there is nothing to undo (returns false).", -1);
        return false;
    }
    StackNode* node = top;
    out = node->data;
    top = node->next;
    delete node;
    count--;
    if (steps) record(STACK_LINE_POP, "pop returns " + describe(out) + " (the newest change); top moves to the next node.", -1);
    return true;
}

bool Stack::peek(RoadChange& out) const {
    if (top == NULL) return false;
    out = top->data;
    return true;
}

int Stack::size() const {
    return count;
}

bool Stack::isEmpty() const {
    return count == 0;
}

StackNode* Stack::getTop() const {
    return top;
}

void Stack::clear() {
    while (top != NULL) {
        StackNode* next = top->next;
        delete top;
        top = next;
    }
    count = 0;
}

void Stack::setStepLog(StepLog* log) {
    steps = log;
}

// "D-E: open -> blocked" using the road names from the step log
string Stack::describe(const RoadChange& c) const {
    string name = steps ? steps->nameOf(c.roadId) : "";
    if (name.empty()) name = "road " + to_string(c.roadId);
    string before = c.oldBlocked ? "blocked" : (c.oldTraffic == 1 ? "open" : stepNum(c.oldTraffic) + "x traffic");
    string after = c.newBlocked ? "blocked" : (c.newTraffic == 1 ? "open" : stepNum(c.newTraffic) + "x traffic");
    return name + " (" + before + " -> " + after + ")";
}

// cells top first: label = road, note = old -> new, a = road id
void Stack::record(int line, string text, int mark) const {
    if (steps == NULL) return;
    steps->begin(line, text, mark, -1, count);
    for (StackNode* cur = top; cur != NULL; cur = cur->next) {
        string name = steps->nameOf(cur->data.roadId);
        string full = describe(cur->data);
        steps->cell(name.empty() ? "road " + to_string(cur->data.roadId) : name, full.substr(full.find('(')), cur->data.roadId, 0, 0);
    }
}
