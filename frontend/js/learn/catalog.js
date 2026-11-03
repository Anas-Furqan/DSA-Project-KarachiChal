// catalog.js: every data structure and algorithm in the project, where it is used, why, Big-O and pseudo-code.
// "places" point at [data-learn] targets on each page; "dryrun" names the visualizer (null = no dry run).
// Pseudo-code line numbers (1 = first line) are the ones the C++ step recorder sends with every step.
const LEARN_CATALOG = [
  {
    id: "dijkstra", name: "Dijkstra", icon: "route", dryrun: "dijkstra",
    desc: "Finds the shortest route between two areas on the road graph.",
    why: "Roads have different lengths and traffic, so we need the shortest weighted path, not the fewest roads. With a min-heap the next closest area is always found in O(log V).",
    ops: [["Shortest path", "O((V + E) log V)"], ["All distances from pickup", "O((V + E) log V)"], ["Skip stale heap entry", "O(1)"]],
    code: [
      "dist[all] = ∞;  dist[src] = 0;  push (0, src)",
      "while heap is not empty:",
      "    (d, u) = popMin()",
      "    if u is already settled: skip (stale entry)",
      "    if u == target: stop",
      "    for each open road (u, v, km):",
      "        if d + km × traffic < dist[v]:",
      "            dist[v] = d + km × traffic;  prev[v] = u;  push (dist[v], v)",
    ],
    places: [
      { page: "rider", label: "Rider → route line on the map", learn: "dijkstra", tip: "This line is the shortest path Dijkstra found from pickup to drop. The fare is based on its length." },
      { page: "admin", section: "roads", label: "Admin → Roads map", learn: "dijkstra", tip: "Blocking a road or adding traffic changes edge weights; active rides are re-routed with Dijkstra." },
    ],
  },
  {
    id: "bfs", name: "BFS", icon: "radar", dryrun: "bfs",
    desc: "Expands area by area, one road (hop) at a time, to find surge zones.",
    why: "Surge only cares how many roads away an area is, not the km. BFS visits every area once in rings of hops, which is exactly that.",
    ops: [["Hops from one area", "O(V + E)"], ["Reachable?", "O(V + E)"]],
    code: [
      "hops[all] = −1;  hops[src] = 0;  enqueue src",
      "while queue is not empty:",
      "    u = dequeue()",
      "    if hops[u] == maxHops: continue",
      "    for each open road (u, v):",
      "        if hops[v] == −1:",
      "            hops[v] = hops[u] + 1;  enqueue v",
    ],
    places: [
      { page: "rider", label: "Rider → surge warning", learn: "bfs", tip: "Demand and free drivers are counted within 2 hops of the pickup with BFS; that gives the surge multiplier." },
      { page: "admin", section: "dashboard", label: "Admin → Dashboard surge zones", learn: "bfs", tip: "Amber circles are areas where BFS found many waiting riders and few drivers within 2 hops." },
    ],
  },
  {
    id: "graph", name: "Graph (adjacency list)", icon: "share-2", dryrun: "dijkstra",
    desc: "Karachi as 30 areas (nodes) and the roads between them (edges).",
    why: "Each area only has a few roads, so an adjacency list uses O(V + E) memory instead of a V × V matrix, and looping over one area's roads is fast.",
    ops: [["Add road", "O(1)"], ["Neighbours of an area", "O(degree)"], ["Find road", "O(degree)"]],
    code: [
      "areas[0..V−1]          // name, lat, lng",
      "roads[0..E−1]          // from, to, km, traffic, blocked",
      "adj[u] = list of road ids touching u",
      "addRoad(u, v, km):  roads[E] = (u, v, km);  adj[u].add(E);  adj[v].add(E)",
      "weight(road) = km × traffic   (∞ if blocked)",
    ],
    places: [
      { page: "rider", label: "Rider → the map", learn: "graph", tip: "Every dot is an area node and every grey line is a road edge of the adjacency-list graph." },
      { page: "admin", section: "dashboard", label: "Admin → Dashboard map", learn: "graph", tip: "The same graph; coloured roads have traffic or are blocked." },
    ],
  },
  {
    id: "nearby-heap", name: "Min-Heap (nearby drivers)", icon: "locate-fixed", dryrun: "heap", heapKind: "nearby",
    desc: "Picks the 10 closest free drivers inside the search radius.",
    why: "One Dijkstra run gives the distance to every area. Pushing drivers into a min-heap by distance and popping 10 times gives the nearest ones without sorting everyone.",
    ops: [["Push driver", "O(log n)"], ["Pop nearest", "O(log n)"], ["10 nearest of n", "O(n log n)"]],
    code: HEAP_CODE(),
    places: [
      { page: "rider", label: "Rider → \"Sent to N drivers\"", learn: "nearby-heap", tip: "These are the drivers popped from the distance min-heap: nearest first, at most 10, within the radius." },
      { page: "driver", label: "Driver → Ride requests", learn: "nearby-heap", tip: "You see this request because you were among the nearest drivers popped from the heap." },
    ],
  },
  {
    id: "bid-heap", name: "Min-Heap (bids)", icon: "hand-coins", dryrun: "heap", heapKind: "bids",
    desc: "Keeps every driver's offer sorted, cheapest first (ties: shorter ETA).",
    why: "Offers arrive and change all the time. A heap inserts in O(log n) and always has the cheapest on top. Old or expired offers are skipped when popped (lazy deletion).",
    ops: [["New offer", "O(log n)"], ["Cheapest offer", "O(1) peek"], ["List sorted", "O(n log n)"]],
    code: HEAP_CODE(),
    places: [
      { page: "rider", label: "Rider → Offers from drivers", learn: "bid-heap", tip: "This list is read from the bid min-heap: cheapest first, then shortest ETA." },
    ],
  },
  {
    id: "event-heap", name: "Min-Heap (event scheduler)", icon: "timer", dryrun: "heap", heapKind: "events",
    desc: "Runs the simulation: the next event (car arrives, offer expires) is always on top.",
    why: "Events are scheduled for future times in any order. A min-heap keyed by time always pops the earliest one. Equal times come out in the order they were scheduled.",
    ops: [["Schedule event", "O(log n)"], ["Next event", "O(log n)"]],
    code: HEAP_CODE(),
    places: [
      { page: "driver", label: "Driver → trip ETA", learn: "event-heap", tip: "\"Reached pickup\" and \"reached drop\" are events in the time heap; when the clock passes them the trip moves on." },
    ],
  },
  {
    id: "approval-queue", name: "Queue (driver approvals)", icon: "user-check", dryrun: "queue", queueKind: "approvals",
    desc: "New drivers wait in the order they registered.",
    why: "First come, first served. A linked queue adds at the rear and removes at the front in O(1); approving someone out of order unlinks them from the middle.",
    ops: [["Register (enqueue)", "O(1)"], ["Oldest (front)", "O(1)"], ["Approve out of order", "O(n)"]],
    code: QUEUE_CODE(),
    places: [
      { page: "admin", section: "approvals", label: "Admin → Driver requests", learn: "approval-queue", tip: "Shown front to rear: the oldest registration is first." },
      { page: "driver", label: "Driver → Under review", learn: "approval-queue", tip: "A new driver waits in the approval queue until the admin decides." },
    ],
  },
  {
    id: "request-queue", name: "Queue (searching requests)", icon: "list-ordered", dryrun: "queue", queueKind: "requests",
    desc: "Requests that are still looking for a driver, oldest first.",
    why: "When a driver comes online, the oldest open request should reach him first. Removing a cancelled or accepted request unlinks one node.",
    ops: [["New request", "O(1)"], ["Oldest", "O(1)"], ["Cancel / accepted", "O(n)"]],
    code: QUEUE_CODE(),
    places: [
      { page: "admin", section: "dashboard", label: "Admin → Dashboard \"Searching\"", learn: "request-queue", tip: "This counts the nodes in the searching-requests queue." },
    ],
  },
  {
    id: "undo-stack", name: "Stack (road undo)", icon: "undo-2", dryrun: "stack",
    desc: "Every road change is pushed, so the last change is undone first.",
    why: "Undo must reverse the newest change first (LIFO). Push and pop at the top are O(1).",
    ops: [["Change road (push)", "O(1)"], ["Undo (pop)", "O(1)"]],
    code: [
      "push(change):",
      "    node = new Node(change);  node.next = top;  top = node",
      "pop():",
      "    if top is null: nothing to undo",
      "    change = top.data;  top = top.next",
      "    put the road back to change.old",
    ],
    places: [
      { page: "admin", section: "roads", label: "Admin → Roads → Undo", learn: "undo-stack", tip: "The badge shows how many changes are on the stack; Undo pops the top one." },
    ],
  },
  {
    id: "hash", name: "Hash Table", icon: "hash", dryrun: "hash",
    desc: "Finds accounts by phone, sessions by token and drivers by plate.",
    why: "Logging in or checking a plate must be instant no matter how many users there are. Hashing goes straight to one bucket: O(1) on average.",
    ops: [["Insert", "O(1) avg"], ["Find", "O(1) avg"], ["Erase", "O(1) avg"], ["Rehash", "O(n), rare"]],
    code: [
      "h = FNV-1a(key)",
      "b = h mod bucketCount",
      "walk bucket[b]: compare each node.key with key",
      "found: insert updates the value, find returns it",
      "if (size + 1) / bucketCount > 0.75: rehash into 2 × buckets, b = h mod new count",
      "bucket[b] = new Node(key, value, next = bucket[b]);  size++",
    ],
    places: [
      { page: "rider", label: "Rider → Log in", learn: "hash-login", tip: "Your phone is hashed to one bucket to find the account, then a session token is stored in another hash table." },
      { page: "driver", label: "Driver → Register → Plate", learn: "hash-plate", tip: "The plate is looked up in the plate hash table, so duplicates are refused in O(1)." },
      { page: "admin", label: "Admin → Log in", learn: "hash-login", tip: "Sessions are kept in a hash table keyed by token." },
    ],
  },
  {
    id: "trie", name: "Trie", icon: "text-search", dryrun: "trie",
    desc: "Suggests area names while you type.",
    why: "Walking a prefix costs O(L) for L letters, no matter how many names are stored. All names below that node share the prefix.",
    ops: [["Insert name", "O(L)"], ["Walk prefix", "O(L)"], ["Collect k names", "O(L + nodes visited)"]],
    code: [
      "node = root",
      "for each letter ch of the prefix:",
      "    i = index(lowercase ch)",
      "    if node.child[i] is null: return []   (no match)",
      "    node = node.child[i]",
      "dfs(node):  if node.isEnd: add node.word",
      "    for i in 0..39:  if node.child[i]: dfs(node.child[i])",
      "return the first 5 words",
    ],
    places: [
      { page: "rider", label: "Rider → pickup and drop search", learn: "trie", tip: "Each letter you type moves one level down the trie; the suggestions are the names below that node." },
      { page: "driver", label: "Driver → \"Where are you now?\"", learn: "trie", tip: "Same trie of area names." },
    ],
  },
  {
    id: "avl", name: "AVL Tree", icon: "git-fork", dryrun: "avl",
    desc: "Keeps drivers sorted by rating for the leaderboard and the rating filter.",
    why: "Ratings change after every trip. An AVL tree stays balanced with rotations, so insert, delete and range queries stay O(log n).",
    ops: [["Insert / delete", "O(log n)"], ["Top 10", "O(log n + 10)"], ["Range query", "O(log n + k)"]],
    code: [
      "insert(node, key):",
      "    if node is null: return new Node(key)",
      "    if key comes before node: node.left = insert(node.left, key)",
      "    else: node.right = insert(node.right, key)",
      "    update height;  bf = height(left) − height(right)",
      "    if bf > 1 and left.bf ≥ 0:  LL → rotateRight(node)",
      "    if bf < −1 and right.bf ≤ 0: RR → rotateLeft(node)",
      "    if bf > 1:  LR → rotateLeft(node.left);  rotateRight(node)",
      "    if bf < −1: RL → rotateRight(node.right);  rotateLeft(node)",
      "    return node",
      "range(node, lo, hi):  visit node",
      "    if node.rating ≤ hi: range(node.left)      (left = higher ratings)",
      "    if lo ≤ node.rating ≤ hi: output node",
      "    if node.rating ≥ lo: range(node.right)     (right = lower ratings)",
    ],
    places: [
      { page: "admin", section: "leaderboard", label: "Admin → Leaderboard", learn: "avl", tip: "An in-order walk of the AVL tree gives the top 10 without sorting." },
      { page: "admin", section: "drivers", label: "Admin → Drivers → rating filter", learn: "avl", tip: "\"Rating from / to\" runs a range query that skips whole subtrees outside the range." },
      { page: "driver", label: "Driver → your rating", learn: "avl", tip: "A new rating removes your old key from the tree and inserts the new one." },
    ],
  },
  {
    id: "linked-list", name: "Linked List", icon: "link", dryrun: "list",
    desc: "Ride history and notifications, newest first.",
    why: "New items always go at the front, which is O(1) with a head pointer. The lists are read from newest to oldest anyway.",
    ops: [["Add newest (pushFront)", "O(1)"], ["Read all", "O(n)"], ["Remove one", "O(n)"]],
    code: [
      "pushFront(value):",
      "    node = new Node(value)",
      "    node.next = head",
      "    head = node;  size++",
      "traverse():",
      "    for (p = head; p != null; p = p.next): visit p.value",
    ],
    places: [
      { page: "rider", label: "Rider → My rides", learn: "linked-list", tip: "Your rides are a linked list: every new ride is pushed at the front." },
      { page: "driver", label: "Driver → Notifications", learn: "linked-list", tip: "Notifications are pushed at the head, newest first." },
    ],
  },
];

function HEAP_CODE() {
  return [
    "push(x):  a[n] = x;  i = n;  n = n + 1",
    "    while i > 0 and a[i] < a[parent(i)]:",
    "        swap a[i], a[parent(i)];  i = parent(i)",
    "popMin():  min = a[0];  a[0] = a[n − 1];  n = n − 1;  i = 0",
    "    while i has a child:",
    "        c = the smaller child of i",
    "        if a[c] < a[i]: swap a[i], a[c];  i = c",
    "        else: stop",
    "    return min",
    "if popped entry is stale or no longer valid: skip it (lazy deletion)",
  ];
}

function QUEUE_CODE() {
  return [
    "enqueue(x):  node = new Node(x)",
    "    if rear: rear.next = node  else: front = node",
    "    rear = node",
    "dequeue():  x = front.value;  front = front.next",
    "    if front is null: rear = null",
    "removeById(x):  walk from front, keep prev",
    "    prev.next = cur.next   (fix front / rear if needed)",
  ];
}

const LEARN_PAGES = { rider: "rider.html", driver: "driver.html", admin: "admin.html", lab: "lab.html" };
