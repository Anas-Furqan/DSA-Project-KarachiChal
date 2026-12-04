# KarachiChal

A ride-hailing simulator for Karachi in C++, built on hand-written data structures for a Data Structures course project.

## Team

| Name | Roll number |
|---|---|
| Anas Furqan | 25K-0577 |
| Ahsan Abbasi | 25K-0961 |

## Features

### Rider
- Register and log in with a phone number.
- Search areas with autocomplete and see the shortest route on the map.
- Fare estimate for Bike, Mini and AC, with surge pricing in busy areas.
- Name your own price, raise it while searching, and choose from driver offers (cheapest first).
- See the assigned driver's vehicle (color, model, plate), name, rating and phone.
- Track the car live, cancel before the trip starts, rate the driver, view ride history.

### Driver
- Register with vehicle details and wait for admin approval.
- Go online in an area and receive requests from nearby riders (within 8 km, same ride type).
- Accept the rider's price, send a counter-offer, or skip.
- Arrived, Start trip and Complete trip steps, earnings and trip history.

### Admin
- Dashboard with a live map, online drivers and active rides.
- Approve or reject drivers in the order they registered.
- Manage drivers and riders: search, filter by rating, edit, suspend, block.
- Roads: add traffic or block a road, active rides are re-routed, undo any change.
- Rides list, driver leaderboard, analytics charts and fare settings.

### Learning Mode
- Every data structure and algorithm has a page: where it is used, why, Big-O and pseudo-code.
- Step-by-step dry runs on the live data: Dijkstra, BFS, heaps, queues, stack, hash table, trie, AVL tree and linked list.
- "Show me" highlights the exact place in the app where a structure is used.

### Live updates
- Pages update through server-sent events, so new requests, offers and ride status changes appear without refreshing.
- Each browser tab keeps its own login, so rider, driver and admin can run side by side.

## Data structures

No STL containers are used. Every structure is written from scratch with plain arrays and nodes.

| Data structure | Where it is used | Big-O |
|---|---|---|
| Graph (adjacency list) | Karachi areas and roads, with traffic and blocks | add road O(1), neighbours O(degree) |
| Dijkstra (with Min-Heap) | routes, fares, ETAs, distance to drivers, re-routing | O((V + E) log V) |
| BFS | surge zones within 2 hops, reachability after a block | O(V + E) |
| Min-Heap | nearest drivers for a request, rider's offers, event scheduler | push / pop O(log n) |
| Queue (linked) | driver approvals, requests still searching | enqueue / dequeue O(1) |
| Stack | undo for road changes | push / pop O(1) |
| Hash Table (chaining) | login by phone, sessions, plates, drivers / riders / rides by id | O(1) average |
| Trie | area search autocomplete | O(L) for a prefix of length L |
| AVL Tree | driver leaderboard and rating range filter | O(log n), range O(log n + k) |
| Linked List | rider and driver history, driver notifications | insert O(1), traverse O(n) |

Full analysis: [docs/COMPLEXITY.md](docs/COMPLEXITY.md).

## Tech stack

- **Backend:** C++17, cpp-httplib (HTTP server), nlohmann/json (JSON), threads for the event loop.
- **Frontend:** HTML, Tailwind CSS, Alpine.js, Leaflet (map), Chart.js, Lucide icons.
- **Storage:** JSON files in `data/`, loaded into the data structures on startup.

## How to run

Needs a C++17 compiler with thread support. On Windows use MinGW-w64 with posix threads (for example from [winlibs.com](https://winlibs.com)); `build.bat` finds it automatically.

```bat
build.bat test      :: build and run the tests
build.bat run       :: build and start the server
restore_demo.bat    :: reset to the clean demo data (server must be stopped)
```

On Linux: `make test` and `make run`.

Open **http://localhost:8080**. The browser needs internet for the map tiles and CDN libraries.

### Demo accounts

| Role | Login | Password |
|---|---|---|
| Admin | `admin` | `admin123` |
| Rider | Ali Khan, `03001111111` | `ali123` |
| Driver (Bike) | Usman Ali, `03002222221` | `driver123` |
| Driver (Mini) | Bilal Ahmed, `03002222222` | `driver123` |
| Driver (AC) | Hamza Siddiqui, `03002222223` | `driver123` |
| Driver (pending) | Omar Farooq, `03002222224` | `driver123` |

More details: [docs/DEMO_ACCOUNTS.md](docs/DEMO_ACCOUNTS.md).

## Folder structure

```
backend/
  ds/        Graph, MinHeap, LinkedQueue, HashTable, Trie, AVLTree, LinkedList, Stack
  core/      ride system, accounts, Dijkstra, BFS, city map, surge, storage
  api/       HTTP routes for auth, rider, driver, admin and Learning Mode
  include/   httplib.h, json.hpp (third-party)
  main.cpp
frontend/
  index.html, rider.html, driver.html, admin.html, lab.html
  css/  js/
data/        karachi_map.json, demo/ (clean demo data)
tests/       test_main.cpp
docs/        project documents
build.bat, Makefile, restore_demo.bat
```

## Docs

- [Complexity analysis](docs/COMPLEXITY.md)
- [Dry runs](docs/DRY_RUNS.md)
- [Edge cases](docs/EDGE_CASES.md)
- [Demo accounts](docs/DEMO_ACCOUNTS.md)
- [Viva script](docs/VIVA_SCRIPT.md)
