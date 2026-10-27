#pragma once
#include <string>

#include "core/DSTrace.h"

using namespace std;

const int TRACE_LOG_SIZE = 400;

struct LogEntry {
    long long seq;
    long long time;
    string source;
    string ds;
    string op;
    string complexity;
    string detail;
};

// Ring buffer (fixed array) of the latest operations from every portal, read by the DS Lab.
class TraceLog {
public:
    TraceLog();

    void addAll(const DSTrace& trace, string source);
    int count() const;
    const LogEntry& at(int i) const;
    long long lastSeq() const;
    void clear();

private:
    LogEntry entries[TRACE_LOG_SIZE];
    int start;
    int used;
    long long nextSeq;
};
