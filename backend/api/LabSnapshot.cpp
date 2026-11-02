#include "api/JsonUtil.h"

#include "api/Server.h"
#include "api/Views.h"

using namespace std;

const int MAX_SHOWN_BUCKETS = 64;
const int MAX_TRIE_NODES = 60;
const int MAX_AVL_NODES = 512;

// phone numbers and session tokens are partly hidden in the Lab
string maskKey(string key, string table) {
    if (table == "sessions" && key.size() > 8) return key.substr(0, 6) + "...";
    if (table == "phones" && key.size() > 7) return key.substr(0, 4) + "***" + key.substr(key.size() - 3);
    return key;
}

json hashTableJson(const HashTable& t, string name) {
    int shown = t.bucketCount() < MAX_SHOWN_BUCKETS ? t.bucketCount() : MAX_SHOWN_BUCKETS;
    json chains = json::array();
    for (int b = 0; b < shown; b++) {
        json chain = json::array();
        for (HashNode* n = t.bucketHead(b); n != NULL; n = n->next) chain.push_back(maskKey(n->key, name));
        chains.push_back(chain);
    }
    json j;
    j["table"] = name;
    j["size"] = t.size();
    j["buckets"] = t.bucketCount();
    j["loadFactor"] = t.loadFactor();
    j["rehashCount"] = t.rehashCount();
    j["longestChain"] = t.longestChain();
    j["chains"] = chains;
    j["shownBuckets"] = shown;
    return j;
}

json ApiServer::heapSnapshot() {
    json items = json::array();
    for (int i = 0; i < sys.events().size(); i++) {
        HeapItem e = sys.events().itemAt(i);
        Ride* r = sys.findRide(e.value);
        json item;
        item["time"] = e.key;
        item["inSeconds"] = e.key - sys.now();
        item["type"] = eventTypeName((EventType)e.type);
        item["rideId"] = e.value;
        item["stale"] = r == NULL || r->eventVersion != e.version;
        items.push_back(item);
    }
    json heap;
    heap["size"] = sys.events().size();
    heap["items"] = items;
    return heap;
}

json ApiServer::queueSnapshot() {
    json waiting = json::array();
    for (QueueNode* q = sys.searchingQueue().getFront(); q != NULL; q = q->next) {
        Ride* r = sys.findRide(q->value);
        if (r == NULL) continue;
        json item = rideJson(*r, sys);
        item["waitedSeconds"] = sys.now() - r->requestTime;
        waiting.push_back(item);
    }
    json approvals = json::array();
    for (QueueNode* q = sys.accounts().pendingDrivers().getFront(); q != NULL; q = q->next) {
        Driver* d = sys.accounts().findDriver(q->value);
        if (d != NULL) approvals.push_back(driverPublicJson(*d));
    }
    json queues;
    queues["waiting"] = waiting;
    queues["approvals"] = approvals;
    return queues;
}

json ApiServer::candidateSnapshot() {
    json list = json::array();
    for (ListNode* p = sys.activeRides().getHead(); p != NULL; p = p->next) {
        Ride* r = sys.findRide(p->value);
        if (r == NULL || r->bidHeap == NULL) continue;
        json items = json::array();
        for (int i = 0; i < r->bidHeap->size(); i++) {
            HeapItem c = r->bidHeap->itemAt(i);
            Driver* d = sys.accounts().findDriver(c.value);
            const Bid* b = sys.findBid(*r, c.value);
            json item;
            item["driverId"] = c.value;
            item["name"] = d != NULL ? d->name : "?";
            item["price"] = c.key;
            item["valid"] = b != NULL && b->version == c.version && sys.bidIsValid(*r, *b);
            items.push_back(item);
        }
        json nearby = json::array();
        for (int i = 0; i < r->nearbyCount; i++) {
            Driver* d = sys.accounts().findDriver(r->nearby[i]);
            json n;
            n["name"] = d != NULL ? d->name : "?";
            n["km"] = r->nearbyKm[i];
            nearby.push_back(n);
        }
        json entry;
        entry["rideId"] = r->id;
        entry["offerFare"] = r->offerFare;
        entry["nearby"] = nearby;
        entry["items"] = items;
        list.push_back(entry);
    }
    return list;
}

json ApiServer::trieSnapshot(string prefix) {
    const CityMap& cityMap = sys.map();
    TrieViewNode view[MAX_TRIE_NODES];
    int count = cityMap.trie().branchView(prefix, view, MAX_TRIE_NODES);
    json nodes = json::array();
    for (int i = 0; i < count; i++) {
        json n;
        n["ch"] = view[i].ch == '\0' ? string("") : string(1, view[i].ch);
        n["parent"] = view[i].parent;
        n["depth"] = view[i].depth;
        n["isEnd"] = view[i].isEnd;
        n["onPath"] = view[i].onPath;
        n["word"] = view[i].word;
        nodes.push_back(n);
    }
    json trie;
    trie["prefix"] = prefix;
    trie["matched"] = cityMap.trie().matchedLength(prefix);
    trie["nodes"] = nodes;
    trie["words"] = cityMap.trie().wordCount();
    trie["nodeCount"] = cityMap.trie().nodeCount();
    return trie;
}

json ApiServer::avlSnapshot() {
    const AVLTree& tree = sys.accounts().leaderboard();
    AVLViewNode* view = new AVLViewNode[MAX_AVL_NODES];
    int count = tree.view(view, MAX_AVL_NODES);
    json nodes = json::array();
    for (int i = 0; i < count; i++) {
        Driver* d = sys.accounts().findDriver(view[i].driverId);
        json n;
        n["id"] = view[i].driverId;
        n["name"] = d != NULL ? d->name : "?";
        n["rating"] = view[i].rating / 100.0;
        n["height"] = view[i].height;
        n["balance"] = view[i].balance;
        n["left"] = view[i].left;
        n["right"] = view[i].right;
        nodes.push_back(n);
    }
    delete[] view;
    json rotations = json::array();
    for (int i = 0; i < tree.lastRotationCount(); i++) rotations.push_back(tree.lastRotation(i));
    json counts;
    counts["LL"] = tree.rotationCount("LL");
    counts["RR"] = tree.rotationCount("RR");
    counts["LR"] = tree.rotationCount("LR");
    counts["RL"] = tree.rotationCount("RL");
    json avl;
    avl["size"] = tree.size();
    avl["height"] = tree.height();
    avl["nodes"] = nodes;
    avl["lastRotations"] = rotations;
    avl["rotationCounts"] = counts;
    return avl;
}

json ApiServer::stackSnapshot() {
    json items = json::array();
    const Graph& g = sys.map().graph();
    for (StackNode* s = sys.undoStack().getTop(); s != NULL; s = s->next) {
        const Road& road = g.getRoad(s->data.roadId);
        json item;
        item["roadId"] = s->data.roadId;
        item["road"] = sys.map().areaName(road.from) + " - " + sys.map().areaName(road.to);
        item["oldTraffic"] = s->data.oldTraffic;
        item["oldBlocked"] = s->data.oldBlocked;
        item["newTraffic"] = s->data.newTraffic;
        item["newBlocked"] = s->data.newBlocked;
        items.push_back(item);
    }
    json stack;
    stack["size"] = sys.undoStack().size();
    stack["items"] = items;
    return stack;
}

// the real current state of every data structure, for the DS Lab
void ApiServer::getSnapshot(const Request& req, Response& res) {
    string table = paramOrEmpty(req, "table");
    const Accounts& accounts = sys.accounts();
    json hash;
    if (table == "rides") {
        hash = hashTableJson(sys.rideTable(), "rides");
    } else if (table == "riders") {
        hash = hashTableJson(accounts.riderTable(), "riders");
    } else if (table == "phones") {
        hash = hashTableJson(accounts.phoneTable(), "phones");
    } else if (table == "plates") {
        hash = hashTableJson(accounts.plateTable(), "plates");
    } else if (table == "sessions") {
        hash = hashTableJson(accounts.sessionTable(), "sessions");
    } else {
        hash = hashTableJson(accounts.driverTable(), "drivers");
    }
    string prefix = CityMap::normalize(paramOrEmpty(req, "prefix"));
    if (prefix.size() > 40) prefix = prefix.substr(0, 40);

    json data;
    data["now"] = sys.now();
    data["heap"] = heapSnapshot();
    data["queues"] = queueSnapshot();
    data["candidates"] = candidateSnapshot();
    data["hash"] = hash;
    data["trie"] = trieSnapshot(prefix);
    data["avl"] = avlSnapshot();
    data["stack"] = stackSnapshot();
    DSTrace trace;
    sendOk(res, data, trace);
}

// entries with seq greater than 'after', oldest first
void ApiServer::getTraceLog(const Request& req, Response& res) {
    int after = 0;
    string afterText = paramOrEmpty(req, "after");
    if (!afterText.empty() && !parseIntStrict(afterText, after)) {
        sendError(res, 400, "INVALID_FIELD", "Query parameter 'after' must be an integer");
        return;
    }
    TraceLog& log = sys.log();
    json entries = json::array();
    for (int i = 0; i < log.count(); i++) {
        const LogEntry& e = log.at(i);
        if (e.seq <= after) continue;
        json item;
        item["seq"] = e.seq;
        item["time"] = e.time;
        item["source"] = e.source;
        item["ds"] = e.ds;
        item["op"] = e.op;
        item["complexity"] = e.complexity;
        item["detail"] = e.detail;
        entries.push_back(item);
    }
    json data;
    data["entries"] = entries;
    data["lastSeq"] = log.lastSeq();
    DSTrace trace;
    sendOk(res, data, trace);
}
