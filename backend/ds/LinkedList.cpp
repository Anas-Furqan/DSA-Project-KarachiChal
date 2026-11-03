#include "ds/LinkedList.h"
#include <cstddef>

using namespace std;

LinkedList::LinkedList() {
    head = NULL;
    count = 0;
    steps = NULL;
}

LinkedList::~LinkedList() {
    clear();
}

void LinkedList::pushFront(int value) {
    ListNode* node = new ListNode;
    node->value = value;
    node->next = head;
    head = node;
    count++;
    if (steps) record(LIST_LINE_HEAD, "pushFront " + nameOf(value) + ": the new node points to the old head and becomes the head.", 0);
}

bool LinkedList::popFront(int& out) {
    if (head == NULL) return false;
    ListNode* node = head;
    out = node->value;
    head = node->next;
    delete node;
    count--;
    return true;
}

bool LinkedList::remove(int value) {
    ListNode* prev = NULL;
    ListNode* cur = head;
    while (cur != NULL) {
        if (cur->value == value) {
            if (prev == NULL) {
                head = cur->next;
            } else {
                prev->next = cur->next;
            }
            delete cur;
            count--;
            return true;
        }
        prev = cur;
        cur = cur->next;
    }
    return false;
}

bool LinkedList::contains(int value) const {
    for (ListNode* cur = head; cur != NULL; cur = cur->next) {
        if (cur->value == value) return true;
    }
    return false;
}

int LinkedList::size() const {
    return count;
}

bool LinkedList::isEmpty() const {
    return count == 0;
}

ListNode* LinkedList::getHead() const {
    return head;
}

void LinkedList::clear() {
    while (head != NULL) {
        ListNode* next = head->next;
        delete head;
        head = next;
    }
    count = 0;
}

void LinkedList::setStepLog(StepLog* log) {
    steps = log;
}

int LinkedList::traverse(int out[], int maxCount) const {
    int found = 0;
    int position = 0;
    for (ListNode* p = head; p != NULL; p = p->next) {
        if (found < maxCount) {
            out[found] = p->value;
            found++;
        }
        if (steps) record(LIST_LINE_VISIT, "Visit " + nameOf(p->value) + " (" + to_string(position + 1) + " of " + to_string(count) + "), then follow next.", position);
        position++;
    }
    if (steps) record(LIST_LINE_VISIT, "p is null: the end of the list. Newest first, without any sorting.", -1);
    return found;
}

string LinkedList::nameOf(int value) const {
    string name = steps ? steps->nameOf(value) : "";
    return name.empty() ? to_string(value) : name;
}

// cells head to tail: label = name or value, a = value
void LinkedList::record(int line, string text, int mark) const {
    if (steps == NULL) return;
    steps->begin(line, text, mark, -1, count);
    for (ListNode* p = head; p != NULL; p = p->next) steps->cell(nameOf(p->value), "", p->value, 0, 0);
}
