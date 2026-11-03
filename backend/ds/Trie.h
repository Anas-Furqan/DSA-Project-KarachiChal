#pragma once
#include <string>

#include "ds/StepLog.h"

using namespace std;

const int TRIE_ALPHABET = 40;
const int MAX_TRIE_PICTURE = 80;

// pseudo-code lines of the Trie entry in frontend/js/learn/catalog.js
const int TRIE_LINE_ROOT = 1;
const int TRIE_LINE_INDEX = 3;
const int TRIE_LINE_MISSING = 4;
const int TRIE_LINE_MOVE = 5;
const int TRIE_LINE_WORD = 6;
const int TRIE_LINE_DFS = 7;
const int TRIE_LINE_RETURN = 8;

struct TrieNode {
    TrieNode* child[TRIE_ALPHABET];
    bool isEnd;
    int value;
    string word;
};

struct TrieMatch {
    string word;
    int value;
};

// The nodes drawn in a Learning Mode step: the prefix path and what is below it.
// kind: 0 = root or path, 1 = below the prefix, 2 = the letter that was not found.
struct TriePicture {
    TrieNode* nodes[MAX_TRIE_PICTURE];
    int parent[MAX_TRIE_PICTURE];
    int depth[MAX_TRIE_PICTURE];
    char ch[MAX_TRIE_PICTURE];
    int kind[MAX_TRIE_PICTURE];
    int count;
    StepLog* log;
};

struct TrieViewNode {
    char ch;
    int parent;
    int depth;
    bool isEnd;
    bool onPath;
    string word;
};

class Trie {
public:
    Trie();
    ~Trie();

    bool insert(string word, int value, string displayName);
    bool contains(string word) const;
    int startsWith(string prefix, TrieMatch results[], int limit, StepLog* log = NULL) const;
    int matchedLength(string prefix) const;
    int branchView(string prefix, TrieViewNode out[], int maxNodes) const;
    int wordCount() const;
    int nodeCount() const;
    void clear();

private:
    TrieNode* root;
    int words;
    int nodes;

    TrieNode* newNode();
    void destroy(TrieNode* node);
    int indexOf(char c) const;
    char charAt(int index) const;
    TrieNode* walk(string prefix) const;
    void collect(TrieNode* node, TrieMatch results[], int& found, int limit, TriePicture* pic = NULL) const;
    void addToPicture(TriePicture& pic, TrieNode* node, int parent, int depth, char ch, int kind) const;
    void addBelow(TriePicture& pic, TrieNode* node, int parent, int depth) const;
    int pictureIndex(const TriePicture& pic, TrieNode* node) const;
    void record(const TriePicture& pic, int line, string text, int mark) const;
    void addSubtree(TrieNode* node, int parentIndex, int depth, TrieViewNode out[], int& count, int maxNodes) const;
};
