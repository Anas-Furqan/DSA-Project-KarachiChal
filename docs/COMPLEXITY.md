# Time Complexity

Symbols: **V** = areas (82), **E** = roads (159), **n** = items in the structure, **L** = length of the text, **k** = results returned, **D** = registered drivers, **R** = rides so far, **q** = rides in the waiting queue, **c** = candidates in one ride's heap, **deg** = number of roads at one area.

## Graph (adjacency list): `backend/ds/Graph`

Storage: an array of areas, an array of roads, and for each area a linked list of `EdgeNode` (`head[u]`).

| Operation | Big-O | Why |
|---|---|---|
| addNode | O(1) | write into the next free array slot |
| addEdge | O(deg) | first checks for a duplicate road and walks to the tail of both lists. Linking itself is O(1) |
| neighbors(u) | O(1) to get, O(deg) to walk | returns the head of u's list |
| findRoad(u, v) | O(deg(u)) | walks u's list |
| setTraffic / setBlocked | O(deg) | findRoad, then one array write |
| effectiveWeight / isUsable | O(1) | array lookup: `baseKm × trafficFactor` |
| clear | O(V + E) | frees every edge node |
| Memory | O(V + E) | a matrix would need O(V²) and O(V) to list neighbours |

**Why a list and not a matrix:** the city is sparse (each area has about 3–4 roads). Dijkstra and BFS only ever ask "what are the neighbours of u", and a list answers that in O(deg).

## Min-Heap: `backend/ds/MinHeap`

A binary heap in a dynamic array (`new` + double when full).

| Operation | Big-O | Why |
|---|---|---|
| push | O(log n) | add at the end, sift up at most the height of the tree |
| popMin | O(log n) | move the last item to the root, sift down |
| peek | O(1) | root is `data[0]` |
| isEmpty / size | O(1) | counter |
| grow | O(n), amortised O(1) per push | copy into an array twice the size |
| itemAt (snapshot) | O(1) each | the inspector draws the array as it is |

Used three ways: (a) the Dijkstra frontier, (b) the **candidate drivers of a booking**, keyed by distance (built once, then the next driver is one `popMin`), and (c) the event scheduler (offer timeout, car reached pickup, car reached drop), keyed by time.

**Why a heap:** a sorted array has O(1) pop but O(n) insert, and an unsorted list has O(1) insert but O(n) pop. Dijkstra and the event scheduler mix pushes and pops, and the heap does both in O(log n). For candidates, re-running a nearest-driver search after every reject would cost a full Dijkstra each time. The heap makes the next driver O(log c).

## Linked Queue: `backend/ds/LinkedQueue`

| Operation | Big-O | Why |
|---|---|---|
| enqueue | O(1) | link after `rear` |
| dequeue | O(1) | unlink `front` |
| peekFront / size / isEmpty | O(1) | pointer / counter |
| removeById (cancel) | O(n) | walk to find the node, then unlink in O(1) |
| contains | O(n) | walk |

Used for (a) rides waiting for a driver and (b) drivers waiting for admin approval, plus BFS.

**Why a linked queue:** FIFO is fair to riders and to new drivers. Both ends are O(1) with no shifting and no fixed size, and a cancelled ride can be unlinked from the middle without moving the others.

## Hash Table (separate chaining): `backend/ds/HashTable`

String keys (integer keys are stored as text), int values. Buckets are an array of `HashNode` linked lists. The hash function is FNV-1a. When the load factor goes over 0.75, the table doubles and rehashes.

| Operation | Big-O | Why |
|---|---|---|
| insert | O(1) average, O(n) worst | hash, then push at the front of one short chain |
| find / contains / get | O(1) average, O(n) worst | hash, then walk one chain |
| erase | O(1) average | unlink from the chain |
| addTo (counter) | O(1) average | find + update |
| rehash | O(n) | every node is re-linked into the new bucket array. It is rare, so amortised O(1) per insert |
| loadFactor / size | O(1) | counters |
| longestChain | O(n + buckets) | for the inspector only |

Where it is used: accounts by phone (login in O(1)), sessions (token → user), drivers / riders / rides by id (id → slot in their array), plate numbers (duplicate check when a driver registers), area name → id, and waiting requests per area (surge demand).

**Why a hash table:** these are all "look up by key" questions. A BST would be O(log n), a hash table is O(1) on average.

## Trie: `backend/ds/Trie`

| Operation | Big-O | Why |
|---|---|---|
| insert | O(L) | one node per character |
| contains | O(L) | walk L edges |
| startsWith(prefix) | O(L + k) | walk L edges, then a DFS that stops after k results (k ≤ 5) |
| matchedLength | O(L) | walk until a character is missing |
| branchView | O(L × 40 + m) | path plus siblings, then m subtree nodes (capped at 60) |

**Why a trie:** checking every area name for a prefix costs O(V × L) on each keystroke. The trie costs O(L) no matter how many names are stored.

## AVL Tree: `backend/ds/AVLTree`

| Operation | Big-O | Why |
|---|---|---|
| insert | O(log n) | BST insert + at most one rotation (single or double) per level going back up |
| remove | O(log n) | BST delete + rebalance on the way up |
| contains | O(log n) | height is at most about 1.44 log₂ n |
| topN(N) | O(log n + N) | in-order walk that stops after N |
| rangeQuery(min, max) | O(log n + k) | in-order walk that skips whole subtrees outside the range (admin rating filter) |
| rotation | O(1) | changes three pointers and two heights |
| rating update | O(log n) | remove the old key + insert the new key |

**Why AVL:** the leaderboard changes after every rated ride and is always read in sorted order. A sorted array needs O(n) shifting per update. A plain BST can turn into a linked list (O(n)) when ratings arrive in sorted order. AVL rotations stop that from happening.

## Singly Linked List: `backend/ds/LinkedList`

| Operation | Big-O | Why |
|---|---|---|
| pushFront | O(1) | new head |
| popFront | O(1) | unlink head |
| traverse (history) | O(n) | head → tail = newest → oldest |
| remove / contains | O(n) | walk |

Used for each rider's and driver's ride history (newest first), each driver's notifications, the list of active ride ids, and the drivers who declined one ride.

## Algorithms

| Algorithm | Big-O | Notes |
|---|---|---|
| Dijkstra shortestPath | O((V + E) log V) | each road can push at most once from each side, and every push/pop is O(log) on the heap. Stops early when the target is popped |
| Dijkstra allDistances | O((V + E) log V) | same loop with no target, settles every area. Used once per booking for the candidate heap |
| Dijkstra traceSteps (dry run) | O((V + E) log V) time, O(steps × (V + heap)) memory | saves the distance table and heap for every pop |
| BFS hopsFrom / isReachable | O(V + E) | our LinkedQueue + a plain `int hops[]` visited array |
| BFS sumWithinHops (surge supply) | O(V + E) | stops expanding at depth 2 |
| Surge recompute (each tick) | O(V × (V + E)) worst case | one BFS per area, but only for areas where someone is waiting |
| Fare | O(1) | (base + perKm × km) × surge |

## Stack: `backend/ds/Stack`

A linked stack of `RoadChange` nodes (road id, old traffic, old blocked, new traffic, new blocked).

| Operation | Big-O | Why |
|---|---|---|
| push | O(1) | new node on top |
| pop | O(1) | unlink the top |
| peek / size / isEmpty | O(1) | pointer / counter |

**Why a stack:** undo always reverses the most recent change first (last in, first out). An array would also work, but a linked stack has no size limit and no resizing.

## Storage (JSON files): `backend/core/Storage`

| Operation | Big-O | Why |
|---|---|---|
| readArray (startup) | O(file size) | read once, then every record is inserted into our data structures |
| writeArray (after a change) | O(n) for n records | write `file.tmp`, then rename it over the real file |

Files are only for saving. No search ever reads a file: logins use the phone hash table, rides use the ride hash table, and so on.

## Trace log: `backend/core/TraceLog`

A ring buffer in a fixed array of 400 entries. `addAll` is O(k) for k new entries. When the buffer is full the oldest entry is overwritten in O(1), with no shifting.

## Ride system operations

| Operation | Big-O | Notes |
|---|---|---|
| register rider / driver | O(L) | name/phone checks + O(1) average hash lookups for phone and plate + save the file O(n) |
| login | O(L) | phone hash lookup + password hash (1000 rounds, constant) + session insert |
| check session (every request) | O(1) average | token → user hash table |
| approve / reject driver | O(p) | `removeById` in the approval queue of p pending drivers |
| quote | O((V + E) log V) | one Dijkstra |
| book | O((V + E) log V + D log D) | Dijkstra for the trip + `allDistances` from the pickup + push every free driver of that type into the candidate heap |
| next offer (reject / timeout) | O(log c) per pop | `popMin`; drivers who are no longer free are skipped (lazy deletion) |
| accept | O((V + E) log V) | Dijkstra from the driver to the pickup |
| driver becomes free (online / trip done) | O(q × ((V + E) log V + D log D)) worst case | walks the waiting queue from the front until one ride can be offered |
| cancel | O(1) average, + O(q) if it was in the waiting queue | |
| rate | O(log D) | AVL delete + insert |
| road change / undo | O(1) stack + O(A × (V + E) log V) | re-route the A active rides that use that road |
| clock tick | O(k log n) for k due events | pop the event heap while the root time ≤ now |
| analytics | O(R + D + 5V) | one pass over the rides, top 5 areas by 5 linear scans |
| leaderboard | O(log D + 10) | AVL topN |
