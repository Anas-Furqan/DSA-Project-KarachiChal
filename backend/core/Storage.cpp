#include "core/Storage.h"
#include <cstdio>
#include <fstream>
#include <sstream>

using namespace std;

bool Storage::fileExists(string path) {
    ifstream f(path.c_str());
    return f.good();
}

bool Storage::readText(string path, string& text) {
    ifstream in(path.c_str(), ios::binary);
    if (!in) return false;
    stringstream buffer;
    buffer << in.rdbuf();
    text = buffer.str();
    return true;
}

bool Storage::writeText(string path, string text) {
    ofstream out(path.c_str(), ios::binary | ios::trunc);
    if (!out) return false;
    out << text;
    out.close();
    return !out.fail();
}

bool Storage::writeArray(string path, const json& data) {
    string tmp = path + ".tmp";
    if (!writeText(tmp, data.dump(2) + "\n")) return false;
    if (rename(tmp.c_str(), path.c_str()) == 0) return true;
    // Windows rename does not replace an existing file. If we crash between
    // these two lines the .tmp file is still complete and readArray uses it.
    remove(path.c_str());
    return rename(tmp.c_str(), path.c_str()) == 0;
}

json Storage::readArray(string path, string& warning) {
    warning = "";
    string tmp = path + ".tmp";
    if (!fileExists(path) && fileExists(tmp)) {
        rename(tmp.c_str(), path.c_str());
        warning = path + " was restored from " + tmp;
    }
    string text;
    if (!readText(path, text)) {
        writeArray(path, json::array());
        warning = path + " not found, created an empty file";
        return json::array();
    }
    json data;
    bool valid = true;
    try {
        data = json::parse(text);
    } catch (exception& e) {
        valid = false;
    }
    if (!valid || !data.is_array()) {
        writeText(path + ".bad", text);
        writeArray(path, json::array());
        warning = path + " is not a valid JSON array, saved a copy as " + path + ".bad and started empty";
        return json::array();
    }
    return data;
}
