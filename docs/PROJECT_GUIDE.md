# KarachiChal: Project Guide

How the project works, what each file does, how the frontend and backend talk, and where every data structure is used, with real examples from the demo.

**Team:** Anas Furqan (25K-0577), Ahsan Abbasi (25K-0961)

---

## 1. The big picture

```
Browser (HTML + JS)  --HTTP / JSON-->  C++ server (httplib)  -->  RideSystem (logic)  -->  our data structures
        ^                                                                                   |
        |------------- live "change" events (Server-Sent Events) <--------------------------|
                                                         JSON files in data/ (save + load only)
```

- **Backend:** one C++ program (`build\karachichal.exe`). It keeps all data in memory inside our own data structures and does every calculation: routes, fares, matching, timers.
- **Frontend:** plain HTML and JS pages. They only display data and send button clicks to the server. They never calculate routes or fares.
- **Files:** JSON files are only for saving. They are read once at startup into the data structures and written again after each change. All searching uses the structures, never the files.

**One-line answer:** *"The browser is only the screen. Every decision is made in C++ with our own data structures, and the frontend asks for it through a REST API."*

---

## 2. Startup: what happens on `build.bat run`

1. `build.bat` finds g++ and compiles everything into `build\karachichal.exe`.
2. **`backend/main.cpp`**:
    - reads the port (default 8080), admin password and data folder (from environment variables, with local defaults);
    - if the data folder is empty, copies the demo data from `data/demo/`;
    - creates a **RideSystem** and calls `init()`: `karachi_map.json` goes into the **Graph**, area names into the **Trie**, and users, drivers, rides, roads and settings from JSON into the **Hash Tables**, **AVL tree**, **Queues** and **Linked Lists**;
    - creates the **ApiServer**, registers all routes, opens the port and starts listening.
3. **Two kinds of threads run together:**
    - **HTTP threads** answer browser requests.
    - **Clock thread** (`ApiServer::clockLoop`): every 100 ms it calls `sys.advance()`, which moves the simulation clock and handles due events from the **event Min-Heap** (offer expired, car reached pickup, car reached drop).
    - Both use one **mutex** (`sysMutex`), so two requests can never change the same ride at the same time.

---

## 3. Backend files

### `backend/ds/`: our data structures (no STL containers)

| File | What it contains | Used by |
|---|---|---|
| `Graph` | Adjacency list: areas = nodes, roads = edges (km, traffic, blocked) | CityMap, Dijkstra, BFS |
| `MinHeap` | Array-based binary heap | Dijkstra, nearest drivers, bids, event scheduler |
| `HashTable` | Chaining hash table, string key to int value | phone to user, token to session, plate to driver, id to ride |
| `LinkedQueue` | FIFO queue of nodes | driver approvals, requests still searching |
| `Stack` | Stack of road changes | admin Undo |
| `Trie` | Prefix tree of area names | area search box |
| `AVLTree` | Self-balancing BST keyed by rating | leaderboard, rating range filter |
| `LinkedList` | Singly linked list | ride history, driver notifications |
| `StepLog` | Records every step of an algorithm | Learning Mode dry runs |

### `backend/core/`: the logic

| File | What it does |
|---|---|
| `Models` | Structs `Rider`, `Driver`, `Ride`, `Bid`, `Settings`, enums (ride type, status, event type), fare rules |
| `CityMap` | Loads `karachi_map.json` into the Graph and Trie; search by name |
| `Dijkstra` | Shortest route between areas (uses MinHeap) |
| `BFS` | Hop counts for surge; "is this area still reachable" after a block |
| `SurgeEngine` | Demand vs free drivers within 2 hops (BFS) gives the surge multiplier |
| `HeapPicks` | Picks the 10 nearest drivers with a heap; pops valid bids cheapest first |
| `Accounts` | Register, login, sessions, password hash (FNV-1a), approval queue, ratings into AVL, notifications |
| `RideSystem` | Central class that owns everything: clock, event heap, settings, saving and loading rides |
| `RequestFlow` | Ride request, nearby drivers, bid / skip, raise fare, accept bid, go online / offline |
| `TripFlow` | Arrived, start trip, complete, cancel, ratings |
| `RoadControl` | Admin traffic and blocks, push on undo stack, re-route active rides |
| `DemoTools` | Demo drivers and rides that bid and drive by themselves |
| `Storage` | Safe JSON read / write (write `.tmp`, then rename) |
| `DSTrace`, `TraceLog` | Records "which DS operation ran, with its Big-O" for the DS Lab |
| `LearnExamples` | Fixed small examples for the dry runs |

### `backend/api/`: the HTTP layer (requests to RideSystem calls)

| File | Contains |
|---|---|
| `Server` | Starts httplib, registers every route, mutex, clock thread, live events (`/api/events`), serves frontend files |
| `AuthRoutes` | register, login, logout, me |
| `RiderRoutes` | quote, request, raise, accept-bid, cancel, current, rate, history |
| `DriverRoutes` | online, offline, current, bid, skip, arrived, start, complete, history |
| `AdminRoutes`, `AdminPeopleRoutes` | approvals, roads, undo, analytics, live dashboard, settings, demo tools; driver and rider management |
| `LearnRoutes`, `LabRoutes`, `LabSnapshot` | dry-run steps and the live state of each structure |
| `Views` | Turns C++ objects into JSON (driver, ride, bid) |
| `JsonUtil` | Safe reading of request fields; one reply format |

`backend/include/httplib.h` and `json.hpp` are third-party, used only for HTTP and JSON, never as data structures.

**Every API reply has the same shape:** `{ ok: true, data: {...}, trace: [...] }` or `{ ok: false, error, code }`. The `trace` lists which data structures were used and their Big-O.

---

## 4. Frontend files

| File | Purpose |
|---|---|
| `index.html` | Landing page: choose Rider, Driver or Admin |
| `rider.html` + `js/rider.js` | Where to, ride type and price, live offers, trip (driver, car, plate), rate |
| `driver.html` + `js/driver.js` | Go online, see requests, bid or skip, arrived / start / complete, earnings |
| `admin.html` + `js/admin/*.js` | One file per section: dashboard, approvals, drivers, riders, rides, roads, leaderboard, analytics, settings |
| `lab.html` | DS Lab: live picture of each structure |
| `js/common/api.js` | Every fetch to the backend (adds the token), toasts, helpers |
| `js/common/auth.js` | Login / logout; token kept in `sessionStorage`, one per tab |
| `js/common/live.js` | `EventSource('/api/events')`; on "change" the page re-fetches |
| `js/common/citymap.js` | Leaflet map: tiles, areas, roads, routes, moving cars. It only draws; routes come from C++ |
| `js/common/areasearch.js` | Area input that calls `/api/search` (Trie) while typing |
| `design.js`, `css/app.css` | Tailwind config, colours, dark mode |
| `modal.js`, `reasons.js` | Dialogs, cancel-reason popup |
| `js/learn/*` | Learning Mode: `catalog.js` (each DS: where, why, Big-O, pseudo-code), `player.js` (steps through a dry run), `viz/*.js` (drawings) |

---

## 5. Where the data comes from

| Data | Source |
|---|---|
| Areas and roads (82 areas, 159 roads) | `data/karachi_map.json`. Approximate coordinates; road km = straight-line distance x 1.3 |
| Riders, drivers, rides, changed roads, settings | `data/users.json`, `drivers.json`, `rides.json`, `roads.json`, `settings.json` |
| Clean demo copy | `data/demo/`, restored with `restore_demo.bat` |
| Map pictures (tiles) | Internet (Stadia on localhost, Esri elsewhere). Background picture only, never routes |

---

## 6. Full ride flow: API and data structure at each step

| Step | Frontend to API | What C++ does (data structure) |
|---|---|---|
| Driver registers | `POST /api/auth/register-driver` | Hash tables check phone and plate are unique, then **enqueue** in approval **Queue** |
| Admin approves | `GET /api/admin/pending-drivers`, `POST /api/admin/approve` | Leaves the queue, status OFFLINE, notification added to **Linked List** |
| Login | `POST /api/auth/login` | **Hash table** finds the phone, checks the password hash, stores a session token |
| Driver goes online | `POST /api/driver/online` | Status AVAILABLE in that area; joins open requests nearby |
| Rider types an area | `GET /api/search?q=gul` | **Trie** prefix search |
| Rider sees prices | `GET /api/rider/quote?from=&to=` | **Dijkstra** gives route and km; fare per type x **surge** (BFS) |
| Rider requests | `POST /api/rider/request` | Ride stored in hash table; Dijkstra from pickup gives every driver's distance; **Min-Heap** picks the 10 nearest free drivers of that type within 8 km; ride **enqueued** in searching queue; expiry event pushed on **event heap** |
| Driver sees the request | live event, then `GET /api/driver/current` | Open requests sent to this driver |
| Driver bids | `POST /api/driver/bid` | Bid pushed in that ride's **bid Min-Heap** (cheapest, then ETA); bid expiry event added |
| Rider sees bids | `GET /api/rider/current` | Pops a copy of the bid heap, skipping stale bids (lazy deletion) |
| Rider accepts | `POST /api/rider/accept-bid` | Driver assigned, ride leaves queue, Dijkstra plans drive to pickup, "reached pickup" event scheduled |
| Car moves | clock thread | Event heap pops due events; car position comes from time along the route |
| Arrived / Start / Complete | `POST /api/driver/arrived`, `/start`, `/complete` | Status changes; on complete: earnings, ride added to both **histories (Linked List)** |
| Rate | `POST /api/rider/rate` | Rating updated in the **AVL tree** (delete old key, insert new) |
| Admin blocks a road | `POST /api/admin/road` | Graph edge updated, old state **pushed on Stack**, active rides re-routed with Dijkstra |
| Undo | `POST /api/admin/undo` | **Pop** the stack, restore the road |

**Live updates:** every change raises `changeVersion`. `/api/events` checks it every 50 ms and sends "change"; every open page re-fetches its `current` data. New requests and offers appear in about 0.1 to 0.5 s without refreshing.

### All API routes

| Group | Routes |
|---|---|
| Auth | `register-rider`, `register-driver`, `login`, `logout`, `me` |
| Rider | `quote`, `request`, `raise`, `accept-bid`, `cancel`, `current`, `rate`, `history`, `nearby` |
| Driver | `online`, `offline`, `current`, `bid`, `skip`, `cancel`, `rate-rider`, `arrived`, `start`, `complete`, `history` |
| Admin | `pending-drivers`, `approve`, `reject`, `drivers` (+ create / update / suspend / delete), `riders` (+ update / block / delete), `ride`, `rides`, `activity`, `road`, `undo`, `analytics`, `live`, `leaderboard`, `settings`, `demo/*`, `reset-rides` |
| Public / Learning | `map`, `search`, `learn/<ds>/dryrun` (dijkstra, heap, avl, bfs, trie, hash, queue, stack, list), `ds/snapshot`, `lab/trace`, `events` (live) |

---

## 7. Every data structure with a real example from the demo

Demo accounts: rider **Ali Khan** (03001111111), drivers **Bilal Ahmed** (Mini, Tariq Road, White Suzuki Alto, KHI-2222) and **Omar Farooq** (Mini, Bahadurabad, Grey Suzuki Cultus, KHI-2244, pending at first), admin **admin**.

### 7.1 Graph (adjacency list)
- **Where:** `backend/ds/Graph`, filled by `CityMap` from `karachi_map.json`.
- **Real example:** Karachi is 82 areas (nodes) and 159 roads (edges). Saddar's adjacency list has 11 roads: Clifton, Boat Basin, Lyari, Kemari, Tariq Road, Bahadurabad, Shahrah-e-Faisal, Empress Market, Frere Hall, I.I. Chundrigar Road, Garden. Each edge stores km, traffic (1x / 2x / 3x) and blocked.
- **Why:** a city map is sparse (few roads per area), so an adjacency list uses O(V + E) memory instead of a V x V matrix.
- **Big-O:** add road O(1), neighbours O(degree).

### 7.2 Dijkstra (with Min-Heap)
- **Where:** `backend/core/Dijkstra`; quote, route, ETA, driver distances, re-routing.
- **Real example:** Ali books **Saddar to Gulshan-e-Iqbal**. Dijkstra finds Saddar to Bahadurabad (6.2 km) to Gulshan-e-Iqbal (7.6 km) = **13.8 km**, estimated Mini fare **Rs 672**. When admin blocks Bahadurabad to Gulshan-e-Iqbal during the trip, Dijkstra runs again and the car takes **Saddar, Bahadurabad, Liaquatabad, Lucky One Mall, Gulshan-e-Iqbal**.
- **Why:** roads have different lengths and traffic, so we need the shortest weighted path, not the fewest roads.
- **Big-O:** O((V + E) log V).

### 7.3 BFS
- **Where:** `backend/core/BFS`, used by `SurgeEngine` and after road blocks.
- **Real example:** if 3 riders are waiting at Saddar and BFS finds only 1 free driver within **2 hops** (roads) of Saddar, the ratio is 3, so the fare gets **2.0x surge**. Rules: ratio below 1 = 1.0x, below 2 = 1.25x, below 3 = 1.5x, otherwise 2.0x. BFS also checks a destination is still reachable after a block ("Destination unreachable due to road block").
- **Why:** surge cares how many roads away an area is, not the km, and BFS visits areas ring by ring in hops.
- **Big-O:** O(V + E).

### 7.4 Min-Heap: nearest drivers
- **Where:** `HeapPicks::pickNearest`, called when a ride is requested.
- **Real example:** Ali requests from Saddar. Bilal is at Tariq Road (4.9 km by road), Omar at Bahadurabad (6.2 km). Both are free Mini drivers within 8 km, so both go into the heap by distance; the nearest pop first. The rider sees "Sent to 2 drivers near Saddar". At most 10 drivers get a request.
- **Why:** we need the k nearest out of many drivers without sorting all of them.
- **Big-O:** push / pop O(log n).

### 7.5 Min-Heap: bids
- **Where:** each `Ride` has its own `bidHeap` (key = price, then ETA).
- **Real example:** Ali offers **Rs 605**. Bilal counter-offers **Rs 655** (+50), Omar accepts at **Rs 605**. The heap puts Omar on top, so the rider sees Omar first, marked "cheapest". If a driver changes his bid or goes offline, the old heap entry is not removed; it is skipped when popped (**lazy deletion**).
- **Why:** the rider always wants the cheapest offer first; the top of the heap is always the minimum.
- **Big-O:** new bid O(log n), cheapest O(1) peek.

### 7.6 Min-Heap: event scheduler
- **Where:** `RideSystem` event heap (key = time), processed by the clock thread every 100 ms.
- **Real example:** when Ali requests, a **REQUEST_EXPIRE** event is pushed for 120 s later; each bid gets a **BID_EXPIRE** 30 s later; after accepting, **REACHED_PICKUP** and **REACHED_DROP** are scheduled from the route time. The clock pops whatever is due. Old events (ride changed since) carry an old version number and are ignored.
- **Why:** many timers at once; the heap always gives the next one in O(log n) instead of checking every ride.
- **Big-O:** schedule O(log n), next event O(log n).

### 7.7 Queue: driver approvals
- **Where:** `Accounts`, a `LinkedQueue` of pending driver ids.
- **Real example:** Omar Farooq registers and waits in the queue; the admin's **Driver requests** page shows him as #1 ("Oldest registration first"). Approve removes him; his phone shows "Your account was approved".
- **Why:** fairness, first registered is first reviewed (FIFO).
- **Big-O:** enqueue / dequeue O(1); approve out of order O(n).

### 7.8 Queue: searching requests
- **Where:** `RideSystem::searching`.
- **Real example:** Ali's ride waits in this queue while drivers bid. When Bilal or Omar comes online later, the system walks the queue and sends him every open request nearby. Accepted or cancelled rides leave the queue.
- **Big-O:** enqueue O(1), remove one O(n).

### 7.9 Stack: road undo
- **Where:** `RoadControl`, a stack of road changes.
- **Real example:** admin blocks **Bahadurabad to Gulshan-e-Iqbal**; the old state (open, 1x traffic) is **pushed**, and the page shows "1 change". **Undo** pops it and the road opens again; active rides re-route back.
- **Why:** the most recent change is undone first (LIFO).
- **Big-O:** push / pop O(1).

### 7.10 Hash Table
- **Where:** `Accounts` and `RideSystem`: phone to user, token to session, plate to driver, id to driver / rider / ride, surge counts.
- **Real example:** Bilal logs in with **03002222222**; the phone table finds his account in O(1) and a new session token is stored. If someone registers with plate **KHI-2222** again, the plate table finds it and returns "This plate number is already registered". Plates are stored without the dash (KHI2222).
- **Why:** login and lookups happen on every request; scanning all users would be O(n).
- **Big-O:** O(1) average insert / find / erase; rehash when load factor > 0.75.

### 7.11 Trie
- **Where:** `CityMap` search, `GET /api/search`.
- **Real example:** Ali types **"gul"** and the box suggests Gulshan-e-Iqbal, Gulistan-e-Johar, Gulberg, Gulbahar, Gulshan-e-Maymar. Later words are also indexed, so typing **"iqbal"** also finds Gulshan-e-Iqbal.
- **Why:** prefix search cost depends on the length of what you typed, not on the number of areas.
- **Big-O:** O(L) for a prefix of length L.

### 7.12 AVL Tree
- **Where:** `Accounts` leaderboard tree, keyed by (rating, driver id).
- **Real example:** after Ali rates Omar **5 stars**, Omar's old key is deleted and the new one inserted; the admin **Leaderboard** (in-order walk) shows him at the top. The admin filter "rating between 4 and 5" is a range query. In the dry run, inserting ratings 1, 3, 2 causes an **LR rotation** and 2 becomes the root.
- **Why:** ratings change all the time; AVL keeps height log n, so top 10 and range queries stay fast.
- **Big-O:** insert / delete O(log n), range O(log n + k).

### 7.13 Linked List
- **Where:** each rider's and driver's `history`, and driver notifications.
- **Real example:** when Omar completes Ali's ride, the ride id is **pushFront**ed into both histories, so the History tab shows the newest first. Omar's notifications show "New ride request: Saddar to Gulshan-e-Iqbal, rider offers Rs 605".
- **Why:** we only add newest at the front and read all in order.
- **Big-O:** insert O(1), traverse O(n).

---

## 8. Likely viva questions

- **Why Min-Heap for bids?** Cheapest first; insert O(log n), cheapest always on top.
- **Why Hash Table for login?** Find by phone in O(1) average instead of scanning all users.
- **Why AVL, not plain BST?** Ratings arrive in skewed order; AVL keeps height log n.
- **Why Queue for approvals?** First registered, first reviewed (FIFO).
- **Why Stack for undo?** Last change undone first (LIFO).
- **BFS vs Dijkstra?** Surge counts roads (hops); routes need weighted km and traffic.
- **Two requests at once?** One mutex around every handler, so ride state cannot be corrupted.
- **Crash during save?** Write `.tmp`, then rename: never half a file. A broken file is renamed `.bad` and the server starts with a warning.
- **Are routes from Google?** No. The map service only draws the background. Routes come from our Dijkstra on our graph.
- **What is lazy deletion?** Old heap entries are not removed immediately; they are skipped when popped.
- **Where is Big-O documented?** `docs/COMPLEXITY.md`; dry runs in `docs/DRY_RUNS.md`; edge cases in `docs/EDGE_CASES.md`.

**Demo tip:** the **Learn** button on every page points at the exact place each data structure is used and can play a dry run on live data.
