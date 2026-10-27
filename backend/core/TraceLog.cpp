#include "core/TraceLog.h"
#include "core/Models.h"

using namespace std;

TraceLog::TraceLog() {
    clear();
}

void TraceLog::clear() {
    start = 0;
    used = 0;
    nextSeq = 1;
}

// when full, the oldest entry is overwritten
void TraceLog::addAll(const DSTrace& trace, string source) {
    long long now = epochSeconds();
    for (TraceNode* t = trace.getHead(); t != NULL; t = t->next) {
        int slot = (start + used) % TRACE_LOG_SIZE;
        if (used == TRACE_LOG_SIZE) {
            slot = start;
            start = (start + 1) % TRACE_LOG_SIZE;
        } else {
            used++;
        }
        entries[slot].seq = nextSeq;
        entries[slot].time = now;
        entries[slot].source = source;
        entries[slot].ds = t->ds;
        entries[slot].op = t->op;
        entries[slot].complexity = t->complexity;
        entries[slot].detail = t->detail;
        nextSeq++;
    }
}

int TraceLog::count() const {
    return used;
}

// i = 0 is the oldest entry
const LogEntry& TraceLog::at(int i) const {
    return entries[(start + i) % TRACE_LOG_SIZE];
}

long long TraceLog::lastSeq() const {
    return nextSeq - 1;
}
