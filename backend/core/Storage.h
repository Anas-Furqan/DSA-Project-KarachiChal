#pragma once
#include "json.hpp"

#include <string>

using namespace std;
using json = nlohmann::json;

// Files are only for saving. Every lookup is done by our data structures after loading.
class Storage {
public:
    // missing file -> empty array (file created); broken file -> copied to .bad, empty array
    static json readArray(string path, string& warning);
    // writes path.tmp first, then renames it over path
    static bool writeArray(string path, const json& data);
    static bool fileExists(string path);

private:
    static bool readText(string path, string& text);
    static bool writeText(string path, string text);
};
