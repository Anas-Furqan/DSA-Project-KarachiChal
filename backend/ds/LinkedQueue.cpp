#include "ds/LinkedQueue.h"
#include <cstddef>

using namespace std;

LinkedQueue::LinkedQueue() {
    front = NULL;
    rear = NULL;
    count = 0;
    steps = NULL;
}

LinkedQueue::~LinkedQueue() {
    clear();
}

void LinkedQueue::enqueue(int value) {
    QueueNode* node = new QueueNode;
    node->value = value;
    node->next = NULL;
    bool wasEmpty = rear == NULL;
    if (rear == NULL) {
        front = node;
    } else {
        rear->next = node;
    }
    rear = node;
    count++;
    if (steps) {
        string where = wasEmpty ? " The queue was empty, so it is both front and rear." : " Linked after the old rear; rear moves to it.";
        record(QUEUE_LINE_REAR, "enqueue " + nameOf(value) + "." + where, count - 1);
    }
}

bool LinkedQueue::dequeue(int& out) {
    if (front == NULL) {
        if (steps) record(QUEUE_LINE_DEQUEUE, "dequeue: front is null, there is nothing to return (false).", -1);
        return false;
    }
    QueueNode* node = front;
    out = node->value;
    front = node->next;
    if (front == NULL) rear = NULL;
    delete node;
    count--;
    if (steps) {
        record(QUEUE_LINE_DEQUEUE, "dequeue returns " + nameOf(out) + " from the front; front moves to the next node.", 0);
        if (front == NULL) record(QUEUE_LINE_EMPTY, "The queue is now empty, so rear is set to null too.", -1);
    }
    return true;
}

bool LinkedQueue::peekFront(int& out) const {
    if (front == NULL) return false;
    out = front->value;
    return true;
}

bool LinkedQueue::removeById(int value) {
    QueueNode* prev = NULL;
    QueueNode* cur = front;
    int position = 0;
    while (cur != NULL) {
        if (cur->value == value) {
            if (steps) record(QUEUE_LINE_WALK, "removeById " + nameOf(value) + ": found it at position " + to_string(position + 1) + ".", position);
            string where = prev == NULL ? "it was the front, so front moves on" : "prev.next skips over it";
            if (prev == NULL) {
                front = cur->next;
            } else {
                prev->next = cur->next;
            }
            if (cur == rear) {
                rear = prev;
                where += "; it was the rear, so rear moves back";
            }
            delete cur;
            count--;
            if (steps) record(QUEUE_LINE_UNLINK, "Unlink " + nameOf(value) + ": " + where + ".", -1);
            return true;
        }
        if (steps) record(QUEUE_LINE_WALK, "removeById " + nameOf(value) + ": " + nameOf(cur->value) + " is not it, keep it as prev and move on.", position);
        prev = cur;
        cur = cur->next;
        position++;
    }
    if (steps) record(QUEUE_LINE_WALK, "removeById " + nameOf(value) + ": reached the end, it is not in the queue (returns false).", -1);
    return false;
}

void LinkedQueue::setStepLog(StepLog* log) {
    steps = log;
}

string LinkedQueue::nameOf(int value) const {
    string name = steps ? steps->nameOf(value) : "";
    return name.empty() ? to_string(value) : name;
}

// cells front to rear: label = name or value, a = value
void LinkedQueue::record(int line, string text, int mark) const {
    if (steps == NULL) return;
    steps->begin(line, text, mark, -1, count);
    for (QueueNode* cur = front; cur != NULL; cur = cur->next) steps->cell(nameOf(cur->value), "", cur->value, 0, 0);
}

bool LinkedQueue::contains(int value) const {
    for (QueueNode* cur = front; cur != NULL; cur = cur->next) {
        if (cur->value == value) return true;
    }
    return false;
}

int LinkedQueue::size() const {
    return count;
}

bool LinkedQueue::isEmpty() const {
    return count == 0;
}

QueueNode* LinkedQueue::getFront() const {
    return front;
}

void LinkedQueue::clear() {
    while (front != NULL) {
        QueueNode* next = front->next;
        delete front;
        front = next;
    }
    rear = NULL;
    count = 0;
}
