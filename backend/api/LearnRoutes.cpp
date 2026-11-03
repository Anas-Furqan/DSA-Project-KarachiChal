#include "api/JsonUtil.h"

#include <cstdlib>

#include "api/Server.h"
#include "core/BFS.h"
#include "core/LearnExamples.h"
#include "core/SurgeEngine.h"

using namespace std;

// Pseudo-code lines of the Dijkstra entry in frontend/js/learn/catalog.js
const int DIJKSTRA_LINE_SKIP = 4;
const int DIJKSTRA_LINE_STOP = 5;
const int DIJKSTRA_LINE_CHECK = 7;
const int DIJKSTRA_LINE_RELAX = 8;

json graphJson(const Graph& g) {
    json nodes = json::array();
    for (int i = 0; i < g.nodeCount(); i++) {
        json n;
        n["id"] = i;
        n["name"] = g.getNode(i).name;
        n["row"] = g.getNode(i).lat;
        n["col"] = g.getNode(i).lng;
        nodes.push_back(n);
    }
    json roads = json::array();
    for (int i = 0; i < g.roadCount(); i++) {
        const Road& r = g.getRoad(i);
        json road;
        road["id"] = r.id;
        road["from"] = r.from;
        road["to"] = r.to;
        road["km"] = r.baseKm;
        road["traffic"] = r.trafficFactor;
        road["blocked"] = r.blocked;
        roads.push_back(road);
    }
    json data;
    data["nodes"] = nodes;
    data["roads"] = roads;
    return data;
}

// one step per heap pop, exactly the rows of the tables in docs/DRY_RUNS.md
json dijkstraJson(const Graph& g, int src, int dst) {
    DijkstraTrace t;
    Dijkstra::traceSteps(g, src, dst, t);
    json steps = json::array();
    for (int i = 0; i < t.stepCount; i++) {
        const DijkstraStep& s = t.steps[i];
        json heap = json::array();
        for (int k = 0; k < s.heapCount; k++) {
            json item;
            item["node"] = s.heap[k].value;
            item["dist"] = s.heap[k].key;
            heap.push_back(item);
        }
        json relaxed = json::array();
        for (int k = 0; k < s.relaxCount; k++) {
            json r;
            r["from"] = s.relaxed[k].from;
            r["to"] = s.relaxed[k].to;
            r["old"] = s.relaxed[k].oldDist;
            r["new"] = s.relaxed[k].newDist;
            relaxed.push_back(r);
        }
        json distances = json::array();
        for (int k = 0; k < g.nodeCount(); k++) distances.push_back(s.dist[k]);
        int line = DIJKSTRA_LINE_CHECK;
        if (s.stale) {
            line = DIJKSTRA_LINE_SKIP;
        } else if (s.popped == dst) {
            line = DIJKSTRA_LINE_STOP;
        } else if (s.relaxCount > 0) {
            line = DIJKSTRA_LINE_RELAX;
        }
        json step;
        step["line"] = line;
        step["text"] = s.explanation;
        step["popped"] = s.popped;
        step["dist"] = s.poppedDist;
        step["stale"] = s.stale;
        step["heap"] = heap;
        step["distances"] = distances;
        step["relaxed"] = relaxed;
        steps.push_back(step);
    }
    json path = json::array();
    for (int i = 0; i < t.result.nodeCount; i++) path.push_back(t.result.nodes[i]);
    json data = graphJson(g);
    data["from"] = src;
    data["to"] = dst;
    data["steps"] = steps;
    data["found"] = t.result.found;
    data["distanceKm"] = t.result.distance;
    data["path"] = path;
    return data;
}

// not an error: the live structure is just empty right now, so the page explains it instead of failing
void sendNoLiveData(Response& res, string message) {
    json data;
    data["example"] = false;
    data["empty"] = true;
    data["input"] = message;
    data["steps"] = json::array();
    DSTrace trace;
    sendOk(res, data, trace);
}

bool readSource(const Request& req, bool& example, Response& res) {
    string source = paramOrEmpty(req, "source");
    if (source.empty() || source == "example") {
        example = true;
    } else if (source == "live") {
        example = false;
    } else {
        sendError(res, 400, "INVALID_FIELD", "source must be live or example");
        return false;
    }
    return true;
}

bool readCase(const Request& req, int maxCase, int& caseNo, Response& res) {
    caseNo = 1;
    if (paramOrEmpty(req, "case").empty()) return true;
    if (!readIntParam(req, "case", caseNo, res)) return false;
    if (caseNo < 1 || caseNo > maxCase) {
        sendError(res, 400, "INVALID_FIELD", "case must be 1 to " + to_string(maxCase));
        return false;
    }
    return true;
}

void ApiServer::getLearnDijkstra(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    json data;
    if (example) {
        int caseNo = 1;
        if (!readCase(req, 4, caseNo, res)) return;
        Graph g;
        int src = 0;
        int dst = 0;
        string title;
        exampleDijkstraCase(caseNo, g, src, dst, title);
        data = dijkstraJson(g, src, dst);
        data["input"] = title + " (docs/DRY_RUNS.md section 1)";
    } else {
        int from = 0;
        int to = 0;
        if (!readIntParam(req, "from", from, res) || !readIntParam(req, "to", to, res)) return;
        const CityMap& cityMap = sys.map();
        if (!checkArea(cityMap, from, "from", res) || !checkArea(cityMap, to, "to", res)) return;
        data = dijkstraJson(cityMap.graph(), from, to);
        data["input"] = "Live map: " + cityMap.areaName(from) + " to " + cityMap.areaName(to) + ", with today's traffic and blocks";
    }
    data["example"] = example;
    DSTrace trace;
    trace.add("Dijkstra", "traceSteps", "O((V+E) log V)", to_string(data["steps"].size()) + " heap pops recorded");
    sys.log().addAll(trace, "learn");
    sendOk(res, data, trace);
}

json stepsJson(const StepLog& log) {
    json steps = json::array();
    for (LearnStep* s = log.getHead(); s != NULL; s = s->next) {
        json cells = json::array();
        for (int i = 0; i < s->cellCount; i++) {
            json c;
            c["label"] = s->cells[i].label;
            c["note"] = s->cells[i].note;
            c["a"] = s->cells[i].a;
            c["b"] = s->cells[i].b;
            c["c"] = s->cells[i].c;
            cells.push_back(c);
        }
        json step;
        step["line"] = s->line;
        step["text"] = s->text;
        step["mark1"] = s->mark1;
        step["mark2"] = s->mark2;
        step["cells"] = cells;
        steps.push_back(step);
    }
    return steps;
}

// open request with the most bids, or the one asked for
Ride* liveBidRide(RideSystem& sys, int rideId) {
    Ride* best = NULL;
    for (int i = 0; i < sys.rideCount(); i++) {
        Ride* r = sys.rideAt(i);
        if (r->status != RideStatus::SEARCHING || r->bidHeap == NULL) continue;
        if (r->id == rideId) return r;
        if (best == NULL || r->bidHeap->size() > best->bidHeap->size()) best = r;
    }
    return rideId > 0 ? NULL : best;
}

void ApiServer::getLearnHeap(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    string kind = paramOrEmpty(req, "kind");
    if (kind != "bids" && kind != "nearby" && kind != "events") {
        sendError(res, 400, "INVALID_FIELD", "kind must be bids, nearby or events");
        return;
    }
    StepLog log;
    string input;
    if (example) {
        int caseNo = 1;
        if (!readCase(req, kind == "nearby" ? 1 : 2, caseNo, res)) return;
        if (kind == "bids") {
            exampleBidCase(caseNo, log, input);
        } else if (kind == "nearby") {
            exampleNearbyCase(log, input);
        } else {
            exampleHeapCase(caseNo, log, input);
        }
        input += " (docs/DRY_RUNS.md)";
    } else if (kind == "bids") {
        int rideId = 0;
        if (!paramOrEmpty(req, "ride").empty() && !readIntParam(req, "ride", rideId, res)) return;
        Ride* r = liveBidRide(sys, rideId);
        if (r == NULL || r->bidHeap->size() == 0) {
            sendNoLiveData(res, "No open request has offers right now. Request a ride and let drivers bid, or use the small example.");
            return;
        }
        log.keyPrefix = "Rs ";
        Bid out[MAX_NEARBY];
        int shown = sys.sortedBids(*r, out, MAX_NEARBY, &log);
        input = "Live: ride #" + to_string(r->id) + ", " + to_string(r->bidHeap->size()) + " heap entries, " + to_string(shown) +
                " offers shown to the rider";
    } else if (kind == "nearby") {
        int area = 0;
        if (!paramOrEmpty(req, "area").empty() && !readIntParam(req, "area", area, res)) return;
        if (!checkArea(sys.map(), area, "area", res)) return;
        double dist[MAX_NODES];
        int ids[MAX_NEARBY];
        double kms[MAX_NEARBY];
        log.keySuffix = " km";
        int found = sys.findNearbyDrivers(area, RideType::MINI, false, dist, ids, kms, MAX_NEARBY, NULL, &log);
        input = "Live: MINI request at " + sys.map().areaName(area) + ", radius " + stepNum(sys.settings().searchRadiusKm) +
                " km, " + to_string(found) + " drivers picked";
    } else {
        const MinHeap& events = sys.events();
        if (events.size() == 0) {
            sendNoLiveData(res, "No events are scheduled right now. Start a ride, or use the small example.");
            return;
        }
        MinHeap copy;
        // a ride can have several events, so each copied entry gets its own value for its name
        for (int i = 0; i < events.size(); i++) {
            HeapItem e = events.itemAt(i);
            log.setName(i, eventTypeName((EventType)e.type) + " #" + to_string(e.value));
            e.value = i;
            copy.push(e);
        }
        log.keyPrefix = "t=";
        log.keySuffix = "s";
        copy.setStepLog(&log);
        copy.record(HEAP_LINE_TAKE, "A copy of the live event heap. The clock is at " + stepNum(sys.now()) + " s; the root is the next event.", 0, -1);
        HeapItem item;
        for (int i = 0; i < 5 && copy.popMin(item); i++) {
        }
        input = "Live: " + to_string(events.size()) + " scheduled events, the next 5 popped from a copy";
    }
    json data;
    data["kind"] = kind;
    data["example"] = example;
    data["input"] = input;
    data["steps"] = stepsJson(log);
    DSTrace trace;
    trace.add("MinHeap", "dryRun", "O(log n) per step", to_string(log.size()) + " heap steps recorded");
    sendOk(res, data, trace);
}

// rating as hundredths, e.g. "4.5" -> 450
bool readRating(const Request& req, string key, int fallback, int& out, Response& res) {
    out = fallback;
    string text = paramOrEmpty(req, key);
    if (text.empty()) return true;
    char* end = NULL;
    double value = strtod(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0' || value < 0 || value > 5) {
        sendError(res, 400, "INVALID_FIELD", key + " must be a rating between 0 and 5");
        return false;
    }
    out = (int)(value * 100 + 0.5);
    return true;
}

void ApiServer::getLearnAvl(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    StepLog log;
    string input;
    if (example) {
        int caseNo = 1;
        if (!readCase(req, 5, caseNo, res)) return;
        exampleAvlCase(caseNo, log, input);
        input += " (docs/DRY_RUNS.md section 5)";
    } else {
        int minRating = 0;
        int maxRating = 0;
        if (!readRating(req, "min", 400, minRating, res) || !readRating(req, "max", 500, maxRating, res)) return;
        if (minRating > maxRating) {
            sendError(res, 400, "INVALID_FIELD", "min must not be above max");
            return;
        }
        const Accounts& accounts = sys.accounts();
        if (accounts.leaderboard().size() == 0) {
            sendNoLiveData(res, "No driver has been rated yet. Finish and rate a trip, or use the small example.");
            return;
        }
        // a copy built from the live tree; the same keys give the same shape
        int max = accounts.driverCount() + 1;
        AVLViewNode* nodes = new AVLViewNode[max];
        int n = accounts.leaderboard().view(nodes, max);
        AVLTree copy;
        for (int i = 0; i < n; i++) {
            copy.insert(nodes[i].rating, nodes[i].driverId);
            Driver* d = accounts.findDriver(nodes[i].driverId);
            if (d != NULL) log.setName(d->id, d->name);
        }
        delete[] nodes;
        copy.setStepLog(&log);
        int* ratings = new int[max];
        int* ids = new int[max];
        int found = copy.rangeQuery(minRating, maxRating, ratings, ids, max);
        delete[] ratings;
        delete[] ids;
        input = "Live leaderboard (" + to_string(n) + " rated drivers): range " + stepNum(minRating / 100.0) + " to " +
                stepNum(maxRating / 100.0) + ", " + to_string(found) + " found";
    }
    json data;
    data["example"] = example;
    data["input"] = input;
    data["steps"] = stepsJson(log);
    DSTrace trace;
    trace.add("AVLTree", "dryRun", "O(log n) per insert", to_string(log.size()) + " tree steps recorded");
    sendOk(res, data, trace);
}

void ApiServer::getLearnBfs(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    StepLog log;
    json data;
    if (example) {
        int caseNo = 1;
        if (!readCase(req, 2, caseNo, res)) return;
        string title;
        exampleBfsCase(caseNo, log, title);
        Graph g;
        buildExampleGraph(g);
        data = graphJson(g);
        data["input"] = title + " (docs/DRY_RUNS.md)";
    } else {
        int area = 0;
        if (!paramOrEmpty(req, "area").empty() && !readIntParam(req, "area", area, res)) return;
        if (!checkArea(sys.map(), area, "area", res)) return;
        int hops[MAX_NODES];
        int reached = BFS::hopsFrom(sys.map().graph(), area, SURGE_HOPS, hops, NULL, &log);
        data = graphJson(sys.map().graph());
        data["input"] = "Live map: surge area around " + sys.map().areaName(area) + ", " + to_string(SURGE_HOPS) + " hops, " +
                        to_string(reached) + " areas reached";
    }
    data["example"] = example;
    data["steps"] = stepsJson(log);
    DSTrace trace;
    trace.add("BFS", "dryRun", "O(V+E)", to_string(log.size()) + " BFS steps recorded");
    sendOk(res, data, trace);
}

void ApiServer::getLearnTrie(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    StepLog log;
    string input;
    if (example) {
        int caseNo = 1;
        if (!readCase(req, 3, caseNo, res)) return;
        exampleTrieCase(caseNo, log, input);
        input += " (docs/DRY_RUNS.md section 4)";
    } else {
        string prefix = paramOrEmpty(req, "prefix");
        if (prefix.empty() || prefix.size() > 30) {
            sendError(res, 400, "INVALID_FIELD", "Type a prefix of 1 to 30 letters");
            return;
        }
        TrieMatch results[5];
        int found = sys.map().search(prefix, results, 5, NULL, &log);
        input = "Live: the " + to_string(sys.map().areaCount()) + " Karachi area names, prefix \"" + prefix + "\", " + to_string(found) + " found";
    }
    json data;
    data["example"] = example;
    data["input"] = input;
    data["steps"] = stepsJson(log);
    DSTrace trace;
    trace.add("Trie", "dryRun", "O(L + k)", to_string(log.size()) + " trie steps recorded");
    sendOk(res, data, trace);
}

void ApiServer::getLearnHash(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    StepLog log;
    string input;
    if (example) {
        exampleHashCase(log, input);
        input += " (docs/DRY_RUNS.md section 10)";
    } else {
        string plate = Accounts::normalizePlate(paramOrEmpty(req, "key"));
        const HashTable& live = sys.accounts().plateTable();
        if (plate.empty()) {
            HashNode* first = NULL;
            for (int b = 0; b < live.bucketCount() && first == NULL; b++) first = live.bucketHead(b);
            if (first == NULL) {
                sendNoLiveData(res, "No driver has registered yet. Use the small example.");
                return;
            }
            plate = first->key;
        }
        // a copy with the same bucket count, so every plate lands in the same bucket as in the live table
        HashTable copy(live.bucketCount());
        for (int b = 0; b < live.bucketCount(); b++) {
            for (HashNode* cur = live.bucketHead(b); cur != NULL; cur = cur->next) copy.insert(cur->key, cur->value);
        }
        copy.setStepLog(&log);
        int driverId = 0;
        bool found = copy.find(plate, driverId);
        input = "Live plate table (" + to_string(live.size()) + " plates, " + to_string(live.bucketCount()) + " buckets): find " + plate + ", " +
                (found ? "driver #" + to_string(driverId) : "not registered");
    }
    json data;
    data["example"] = example;
    data["input"] = input;
    data["steps"] = stepsJson(log);
    DSTrace trace;
    trace.add("HashTable", "dryRun", "O(1) avg", to_string(log.size()) + " hash steps recorded");
    sendOk(res, data, trace);
}

string rideName(RideSystem& sys, int rideId) {
    Ride* r = sys.findRide(rideId);
    if (r == NULL) return "#" + to_string(rideId);
    return "#" + to_string(rideId) + " " + sys.map().areaName(r->pickup) + " to " + sys.map().areaName(r->drop);
}

json linearJson(const StepLog& log, string input, bool example) {
    json data;
    data["example"] = example;
    data["input"] = input;
    data["steps"] = stepsJson(log);
    return data;
}

// live queues are rebuilt by enqueueing their items in order, so the dry run shows how they grew
void ApiServer::getLearnQueue(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    string kind = paramOrEmpty(req, "kind");
    if (kind != "approvals" && kind != "requests") {
        sendError(res, 400, "INVALID_FIELD", "kind must be approvals or requests");
        return;
    }
    StepLog log;
    string input;
    if (example) {
        int caseNo = kind == "approvals" ? 4 : 1;
        if (kind == "requests" && !readCase(req, 3, caseNo, res)) return;
        exampleQueueCase(caseNo, log, input);
        input += kind == "approvals" ? " (docs/DRY_RUNS.md section 8)" : " (docs/DRY_RUNS.md section 3)";
    } else {
        const LinkedQueue& live = kind == "approvals" ? sys.accounts().pendingDrivers() : sys.searchingQueue();
        if (live.isEmpty()) {
            sendNoLiveData(res, kind == "approvals" ? "No driver is waiting for approval. Register one, or use the small example."
                                                                 : "No request is searching right now. Request a ride, or use the small example.");
            return;
        }
        LinkedQueue copy;
        copy.setStepLog(&log);
        for (QueueNode* q = live.getFront(); q != NULL; q = q->next) {
            if (kind == "approvals") {
                Driver* d = sys.accounts().findDriver(q->value);
                log.setName(q->value, d != NULL ? d->name : "#" + to_string(q->value));
            } else {
                log.setName(q->value, rideName(sys, q->value));
            }
            copy.enqueue(q->value);
        }
        input = string(kind == "approvals" ? "Live approval queue: " : "Live searching requests: ") + to_string(live.size()) + " waiting, oldest at the front";
    }
    DSTrace trace;
    trace.add("LinkedQueue", "dryRun", "O(1) per step", to_string(log.size()) + " queue steps recorded");
    sendOk(res, linearJson(log, input, example), trace);
}

void ApiServer::getLearnStack(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    StepLog log;
    string input;
    if (example) {
        exampleStackCase(log, input);
        input += " (docs/DRY_RUNS.md section 7)";
    } else {
        const Stack& live = sys.undoStack();
        if (live.isEmpty()) {
            sendNoLiveData(res, "No road change can be undone right now. Change a road in Admin, or use the small example.");
            return;
        }
        const Graph& g = sys.map().graph();
        for (int i = 0; i < g.roadCount(); i++) {
            const Road& r = g.getRoad(i);
            log.setName(r.id, g.getNode(r.from).name + " - " + g.getNode(r.to).name);
        }
        // pushed again from the bottom, so the steps show the order the admin made the changes
        int n = live.size();
        RoadChange* changes = new RoadChange[n];
        int k = n;
        for (StackNode* s = live.getTop(); s != NULL; s = s->next) changes[--k] = s->data;
        Stack copy;
        copy.setStepLog(&log);
        for (int i = 0; i < n; i++) copy.push(changes[i]);
        delete[] changes;
        RoadChange top;
        copy.pop(top);
        input = "Live undo stack: " + to_string(n) + " road changes; the last step is what Undo would do now";
    }
    DSTrace trace;
    trace.add("Stack", "dryRun", "O(1) per step", to_string(log.size()) + " stack steps recorded");
    sendOk(res, linearJson(log, input, example), trace);
}

void ApiServer::getLearnList(const Request& req, Response& res) {
    bool example = true;
    if (!readSource(req, example, res)) return;
    StepLog log;
    string input;
    if (example) {
        exampleListCase(log, input);
        input += " (docs/DRY_RUNS.md section 11)";
    } else {
        const Accounts& accounts = sys.accounts();
        Rider* best = NULL;
        for (int i = 0; i < accounts.riderCount(); i++) {
            Rider* r = accounts.riderAt(i);
            if (best == NULL || r->history.size() > best->history.size()) best = r;
        }
        if (best == NULL || best->history.isEmpty()) {
            sendNoLiveData(res, "No rider has a ride yet. Book a ride, or use the small example.");
            return;
        }
        // rebuilt oldest first with pushFront, then read from the head like the "My rides" page
        int n = best->history.size();
        int* ids = new int[n];
        int k = n;
        for (ListNode* p = best->history.getHead(); p != NULL; p = p->next) {
            ids[--k] = p->value;
            log.setName(p->value, rideName(sys, p->value));
        }
        LinkedList copy;
        copy.setStepLog(&log);
        for (int i = 0; i < n; i++) copy.pushFront(ids[i]);
        copy.traverse(ids, n);
        delete[] ids;
        input = "Live: " + best->name + "'s ride history (" + to_string(n) + (n == 1 ? " ride)" : " rides)");
    }
    DSTrace trace;
    trace.add("LinkedList", "dryRun", "O(1) per step", to_string(log.size()) + " list steps recorded");
    sendOk(res, linearJson(log, input, example), trace);
}
