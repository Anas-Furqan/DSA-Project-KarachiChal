#include "ds/Stack.h"
#include <cstddef>

using namespace std;

Stack::Stack() {
    top = NULL;
    count = 0;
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
}

bool Stack::pop(RoadChange& out) {
    if (top == NULL) return false;
    StackNode* node = top;
    out = node->data;
    top = node->next;
    delete node;
    count--;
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
