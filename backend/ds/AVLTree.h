#pragma once
#include <string>

#include "ds/StepLog.h"

using namespace std;

const int MAX_LAST_ROTATIONS = 10;

// pseudo-code lines of the AVL entry in frontend/js/learn/catalog.js
const int AVL_LINE_START = 1;
const int AVL_LINE_NEW = 2;
const int AVL_LINE_LEFT = 3;
const int AVL_LINE_RIGHT = 4;
const int AVL_LINE_BALANCE = 5;
const int AVL_LINE_LL = 6;
const int AVL_LINE_RR = 7;
const int AVL_LINE_LR = 8;
const int AVL_LINE_RL = 9;
const int AVL_LINE_DONE = 10;
const int AVL_LINE_VISIT = 11;
const int AVL_LINE_GO_LEFT = 12;
const int AVL_LINE_OUTPUT = 13;
const int AVL_LINE_GO_RIGHT = 14;

// Ordered by rating (high first), then driver id (low first), so keys are unique.
// Ratings are kept as hundredths: 4.73 -> 473.
struct AVLNode {
    int rating;
    int driverId;
    int height;
    AVLNode* left;
    AVLNode* right;
};

struct AVLViewNode {
    int rating;
    int driverId;
    int height;
    int balance;
    int left;
    int right;
};

class AVLTree {
public:
    AVLTree();
    ~AVLTree();

    bool insert(int rating, int driverId);
    bool remove(int rating, int driverId);
    bool contains(int rating, int driverId) const;
    int topN(int ratings[], int driverIds[], int n) const;
    int rangeQuery(int minRating, int maxRating, int ratings[], int driverIds[], int maxOut) const;
    int size() const;
    int height() const;
    void clear();

    void clearLastRotations();
    int lastRotationCount() const;
    string lastRotation(int i) const;
    int rotationCount(string kind) const;

    int view(AVLViewNode out[], int maxNodes) const;
    bool isValidAVL() const;
    void setStepLog(StepLog* log);

private:
    AVLNode* root;
    int count;
    StepLog* steps;
    string pendingRotation;
    string lastRotations[MAX_LAST_ROTATIONS];
    int numLastRotations;
    int countLL;
    int countRR;
    int countLR;
    int countRL;

    bool comesBefore(int rating1, int id1, int rating2, int id2) const;
    int heightOf(AVLNode* node) const;
    int balanceOf(AVLNode* node) const;
    void updateHeight(AVLNode* node);
    void destroy(AVLNode* node);
    void recordRotation(string text);
    string describe(AVLNode* node) const;

    AVLNode* rotateRight(AVLNode* y);
    AVLNode* rotateLeft(AVLNode* x);
    AVLNode* rebalance(AVLNode* node);
    AVLNode* insertAt(AVLNode* node, int rating, int driverId, bool& inserted);
    AVLNode* removeAt(AVLNode* node, int rating, int driverId, bool& removed);
    void collectTop(AVLNode* node, int ratings[], int driverIds[], int& found, int n) const;
    void collectRange(AVLNode* node, int minRating, int maxRating, int ratings[], int driverIds[], int& found, int maxOut) const;
    int exportNode(AVLNode* node, AVLViewNode out[], int& count, int maxNodes) const;
    bool validate(AVLNode* node, int& h) const;
    string label(AVLNode* node) const;
    string keyText(int rating, int driverId) const;
    int indexOf(AVLNode* node, AVLNode* target, int& counter) const;
    int subtreeSize(AVLNode* node) const;
    void addCells(AVLNode* node, int& counter) const;
    void record(int line, string text, AVLNode* focus1, AVLNode* focus2) const;
    void afterChild(AVLNode* parent, AVLNode* child, bool wasEmpty, bool inserted, string side);
    bool inOrderCheck(AVLNode* node, int& lastRating, int& lastId, bool& first) const;
};
