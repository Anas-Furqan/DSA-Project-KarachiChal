#include "ds/HashTable.h"

using namespace std;

HashTable::HashTable(int initialBuckets) {
    if (initialBuckets < 1) initialBuckets = 1;
    numBuckets = initialBuckets;
    buckets = new HashNode*[numBuckets];
    for (int i = 0; i < numBuckets; i++) buckets[i] = NULL;
    count = 0;
    rehashes = 0;
    steps = NULL;
}

HashTable::~HashTable() {
    clear();
    delete[] buckets;
}

// FNV-1a hash
unsigned int HashTable::hashString(const string& key) const {
    unsigned int h = 2166136261u;
    for (int i = 0; i < (int)key.size(); i++) {
        h = h ^ (unsigned char)key[i];
        h = h * 16777619u;
    }
    return h;
}

int HashTable::indexOf(const string& key) const {
    return (int)(hashString(key) % (unsigned int)numBuckets);
}

HashNode* HashTable::findNode(const string& key) const {
    HashNode* cur = buckets[indexOf(key)];
    while (cur != NULL) {
        if (cur->key == key) return cur;
        cur = cur->next;
    }
    return NULL;
}

void HashTable::rehash() {
    int oldCount = numBuckets;
    HashNode** old = buckets;
    numBuckets = numBuckets * 2;
    buckets = new HashNode*[numBuckets];
    for (int i = 0; i < numBuckets; i++) buckets[i] = NULL;

    for (int i = 0; i < oldCount; i++) {
        HashNode* cur = old[i];
        while (cur != NULL) {
            HashNode* next = cur->next;
            int b = indexOf(cur->key);
            cur->next = buckets[b];
            buckets[b] = cur;
            cur = next;
        }
    }
    delete[] old;
    rehashes++;
    if (steps) record(HASH_LINE_REHASH, "Rehash: " + to_string(oldCount) + " buckets became " + to_string(numBuckets) + ", every key moved to hash mod " + to_string(numBuckets) + ".", -1, -1);
}

bool HashTable::insert(string key, int value) {
    HashNode* existing = steps ? walkChain(key, "insert") : findNode(key);
    if (existing != NULL) {
        existing->value = value;
        if (steps) record(HASH_LINE_FOUND, "\"" + key + "\" is already here: just update its value to " + to_string(value) + ".", indexOf(key), -1);
        return false;
    }
    if ((double)(count + 1) / numBuckets > 0.75) {
        if (steps) record(HASH_LINE_REHASH, "Load would be " + to_string(count + 1) + " / " + to_string(numBuckets) + " > 0.75: rehash first.", -1, -1);
        rehash();
    }
    int b = indexOf(key);
    HashNode* node = new HashNode;
    node->key = key;
    node->value = value;
    node->next = buckets[b];
    buckets[b] = node;
    count++;
    if (steps) {
        string collision = node->next != NULL ? " (a collision: it is chained in front of the others)" : "";
        record(HASH_LINE_ADD, "Add \"" + key + "\" at the head of bucket " + to_string(b) + collision + ". Size " + to_string(count) + ".", b, 0);
    }
    return true;
}

HashNode* HashTable::walkChain(const string& key, string action) const {
    unsigned int h = hashString(key);
    int b = indexOf(key);
    record(HASH_LINE_HASH, action + " \"" + key + "\": FNV-1a hash = " + to_string(h) + ".", -1, -1);
    record(HASH_LINE_BUCKET, to_string(h) + " mod " + to_string(numBuckets) + " = bucket " + to_string(b) + ".", b, -1);
    int position = 0;
    for (HashNode* cur = buckets[b]; cur != NULL; cur = cur->next) {
        bool same = cur->key == key;
        record(HASH_LINE_WALK, "Compare with \"" + cur->key + "\": " + (same ? "same key." : "different, go to the next node."), b, position);
        if (same) return cur;
        position++;
    }
    record(HASH_LINE_WALK, position == 0 ? "Bucket " + to_string(b) + " is empty." : "End of the chain: the key is not here.", b, -1);
    return NULL;
}

// cell 0: a = -1, b = size, c = bucket count. Other cells: label = key, note = value, a = bucket, b = place in chain
void HashTable::record(int line, string text, int bucket, int position) const {
    if (steps == NULL) return;
    steps->begin(line, text, bucket, position, count + 1);
    steps->cell("", "", -1, count, numBuckets);
    for (int i = 0; i < numBuckets; i++) {
        int place = 0;
        for (HashNode* cur = buckets[i]; cur != NULL; cur = cur->next) {
            steps->cell(cur->key, to_string(cur->value), i, place, 0);
            place++;
        }
    }
}

void HashTable::setStepLog(StepLog* log) {
    steps = log;
}

bool HashTable::insert(int key, int value) {
    return insert(to_string(key), value);
}

bool HashTable::find(string key, int& value) const {
    HashNode* node = steps ? walkChain(key, "find") : findNode(key);
    if (node == NULL) return false;
    value = node->value;
    if (steps) record(HASH_LINE_FOUND, "Found: \"" + key + "\" has value " + to_string(value) + ".", indexOf(key), -1);
    return true;
}

bool HashTable::find(int key, int& value) const {
    return find(to_string(key), value);
}

bool HashTable::contains(string key) const {
    return findNode(key) != NULL;
}

bool HashTable::contains(int key) const {
    return contains(to_string(key));
}

bool HashTable::erase(string key) {
    int b = indexOf(key);
    HashNode* prev = NULL;
    HashNode* cur = buckets[b];
    while (cur != NULL) {
        if (cur->key == key) {
            if (prev == NULL) {
                buckets[b] = cur->next;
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

bool HashTable::erase(int key) {
    return erase(to_string(key));
}

int HashTable::get(string key) const {
    int value = 0;
    find(key, value);
    return value;
}

int HashTable::get(int key) const {
    return get(to_string(key));
}

void HashTable::addTo(string key, int delta) {
    HashNode* node = findNode(key);
    if (node == NULL) {
        insert(key, delta);
    } else {
        node->value += delta;
    }
}

void HashTable::addTo(int key, int delta) {
    addTo(to_string(key), delta);
}

int HashTable::size() const {
    return count;
}

bool HashTable::isEmpty() const {
    return count == 0;
}

int HashTable::bucketCount() const {
    return numBuckets;
}

double HashTable::loadFactor() const {
    return (double)count / numBuckets;
}

int HashTable::rehashCount() const {
    return rehashes;
}

int HashTable::longestChain() const {
    int best = 0;
    for (int i = 0; i < numBuckets; i++) {
        int length = 0;
        for (HashNode* cur = buckets[i]; cur != NULL; cur = cur->next) length++;
        if (length > best) best = length;
    }
    return best;
}

HashNode* HashTable::bucketHead(int b) const {
    if (b < 0 || b >= numBuckets) return NULL;
    return buckets[b];
}

void HashTable::clear() {
    for (int i = 0; i < numBuckets; i++) {
        HashNode* cur = buckets[i];
        while (cur != NULL) {
            HashNode* next = cur->next;
            delete cur;
            cur = next;
        }
        buckets[i] = NULL;
    }
    count = 0;
}
