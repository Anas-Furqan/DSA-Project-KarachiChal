---
title: KarachiChal
emoji: 🚕
colorFrom: green
colorTo: gray
sdk: docker
app_port: 7860
---

# KarachiChal

A ride booking system for Karachi, built for a Data Structures course project.

There are three kinds of users. **Riders** book a Bike, Mini or AC car. **Drivers** register, wait for approval, go online and accept ride offers. The **Admin** approves drivers and manages roads. A C++ backend does all the work with hand-written data structures. A small DS Lab page shows the real state of every structure for the viva.

No STL containers are used (no `vector`, `map`, `queue`, `priority_queue`, `stack`, `pair`, `sort`, ...). Only plain arrays and our own node-based structures.

**Member:** Anas Furqan (25K-0577)

## Pages

| Page | URL | What it does |
|---|---|---|
| Landing | `/` | choose Rider, Driver or Admin |
| Rider | `/rider.html` | register / log in, choose pickup and drop, see the fare, book, track the driver, rate, history |
| Driver | `/driver.html` | register, wait for approval, go online, accept or reject offers, arrived → start → complete, earnings, history |
| Admin | `/admin.html` | dashboard with live map, driver approvals, drivers (search + rating filter), rides, roads (traffic / block / undo), leaderboard, analytics, demo tools |
| DS Lab | `/lab.html` | live log of every operation, event heap, candidate heaps, queues, hash tables, trie, AVL tree, undo stack, Dijkstra dry run |

Each tab keeps its own login in `sessionStorage`, so the rider, driver and admin pages can be open in three tabs at once.

## How a ride works

1. A driver registers and waits in the **approval queue**. The admin approves him.
2. The driver goes online in an area.
3. A rider picks pickup and drop. The **Trie** suggests areas, and **Dijkstra** gives the route, distance, ETA and the fare for each ride type before booking.
4. On booking, one Dijkstra from the pickup gives the distance to every area. Every free driver of that type goes into a **Min-Heap by distance**. The nearest driver gets an offer with 30 seconds to answer. If he rejects or the time runs out, the next driver is one `popMin` away. Drivers who went offline in the meantime are skipped when popped (lazy deletion). If nobody is left, the ride waits in a FIFO **queue** and is offered as soon as a driver becomes free.
5. The car drives on the map. The driver presses Arrived → Start trip → Complete trip, and each button only works once the car is really there. Travel time uses 30 km/h divided by the admin "demo speed" (default 10x, so a trip takes about a minute in the viva).
6. The rider rates the driver. The rating goes into the **AVL** leaderboard, and the ride goes into both **linked-list** histories.
7. At any time the admin can add traffic or block a road. Active rides are re-routed, and each change is pushed on a **stack** so it can be undone.

## Data structures

| Structure | File | Job in the app | Main Big-O |
|---|---|---|---|
| Hash Table (chaining) | `backend/ds/HashTable` | login by phone, sessions, drivers / riders / rides by id, plate duplicates, surge counts | O(1) avg |
| Linked Queue | `backend/ds/LinkedQueue` | driver approvals, rides waiting for a driver (with cancel) | O(1) enqueue / dequeue |
| Min-Heap | `backend/ds/MinHeap` | Dijkstra, candidate drivers per booking, event scheduler (offer timeout, arrivals) | O(log n) |
| Graph (adjacency list) | `backend/ds/Graph` | 30 areas and 51 roads with traffic and blocks | O(deg) neighbours |
| Dijkstra | `backend/core/Dijkstra` | quote, route, ETA, candidate distances, re-routing, dry run | O((V+E) log V) |
| BFS | `backend/core/BFS` | surge (free drivers within 2 hops), reachability after a block | O(V+E) |
| Trie | `backend/ds/Trie` | area search in every portal | O(L) |
| AVL Tree | `backend/ds/AVLTree` | leaderboard and the admin "rating between X and Y" filter | O(log n), range O(log n + k) |
| Singly Linked List | `backend/ds/LinkedList` | rider and driver history, driver notifications | O(1) insert |
| Stack | `backend/ds/Stack` | admin undo for road changes | O(1) push / pop |

The full Big-O list with reasons is in [docs/COMPLEXITY.md](docs/COMPLEXITY.md). Hand-traced test cases are in [docs/DRY_RUNS.md](docs/DRY_RUNS.md), and every edge case is in [docs/EDGE_CASES.md](docs/EDGE_CASES.md).

## Saved data

The server saves to JSON files in `data/`: `users.json` (riders), `drivers.json`, `rides.json` and `roads.json` (only roads with traffic or blocks). They are pretty-printed, so you can open them.

- Files are **only for saving**. On startup each file is read once and every record is put into our data structures. All searching uses those structures, never the files.
- Each save writes `file.json.tmp` first and then renames it, so a crash cannot leave half a file.
- A missing file is created empty. A broken file is copied to `file.json.bad` and the server starts empty with a warning. Bad records are skipped, and for duplicate ids the first record is kept.
- Passwords are stored only as a hash from our own simple function (FNV-1a, salted with the phone, 1000 rounds). This is fine for a course project but **not real security**.
- Rides that were still running when the server stopped are marked cancelled ("Server restarted"), and drivers come back offline.
- `data/karachi_map.json` is the fixed city map. Coordinates are **approximate**. Road length = straight-line (haversine) distance × 1.3.

To start from scratch, stop the server and delete the data files. When the data folder has none of them, the server copies the demo data from `data/demo/` into it on startup.

**Admin login:** username `admin`, password `admin123` (local runs). If the `ADMIN_PASSWORD` environment variable is set, that password is used instead.

## Build and run

You need a C++17 compiler with thread support. On Windows that means MinGW-w64 with posix threads (for example from [winlibs.com](https://winlibs.com)). The old MinGW 6.x cannot compile `std::thread`. `build.bat` looks for a suitable g++ by itself.

### Windows

```bat
build.bat          :: build the server  -> build\karachichal.exe
build.bat test     :: build and run the tests
build.bat run      :: build and start the server
build.bat clean
```

### Linux / make

```sh
make               # build the server -> build/karachichal
make test          # build and run the tests
make run           # build and start the server
make clean
```

Start the server **from the project root**, then open **http://localhost:8080**. A different port can be given, for example `build/karachichal 9000`. The pages load Leaflet, Chart.js and the Inter font from CDNs and map tiles from OpenStreetMap, so the browser needs internet. Routes never come from a map service. They always come from our Dijkstra.

## Deploy on Hugging Face

The `Dockerfile` builds the server with g++ and the Makefile on Debian (the tests must pass), then runs it as user id 1000 on port 7860.

1. Create a new Space with the **Docker** SDK and push this repository to it. The YAML block at the top of this README configures the Space.
2. In the Space settings add a secret `ADMIN_PASSWORD` (at least 6 characters). Without it the server refuses to start.
3. The app saves to `/data` (`DATA_DIR`). Space storage is reset on every restart, so each start begins with a fresh copy of `data/demo/`.

| Variable | Docker | Local default |
|---|---|---|
| `PORT` | 7860 | 8080 (or the command line argument) |
| `ADMIN_PASSWORD` | required (Space secret) | `admin123` |
| `DATA_DIR` | `/data` | `data/` next to the map |

## Demo for the viva

Open four browser tabs:

1. **Admin** (`/admin.html`): log in as admin.
2. **Driver** (`/driver.html`): register a driver. In the admin tab, open *Driver approvals* and approve him. Back in the driver tab, go online.
3. **Rider** (`/rider.html`): register, pick Saddar → Gulshan-e-Iqbal, see the prices, book.
4. **DS Lab** (`/lab.html`): show the *Candidate heaps* tab while the offer is waiting. Then the driver accepts, and the car drives to the pickup.
5. The driver presses *I have arrived* → *Start trip*. In the admin tab, open *Roads* and block a road on the route: the car is re-routed. Show the *Undo stack* in the Lab, then press *Undo*.
6. The driver presses *Complete trip*, and the rider rates 5 stars. Show the histories, the admin leaderboard and the Lab *AVL tree* and *Live log*.

For a busier demo, *Admin → Demo tools* adds demo drivers (they accept and drive by themselves) and demo ride requests.

## API

All responses are JSON: `{ "ok": true, "data": ..., "trace": [...] }` or `{ "ok": false, "error": "...", "code": "..." }`. Protected routes need the header `Authorization: Bearer <token>`.

| Group | Routes |
|---|---|
| Auth | `POST /api/auth/register-rider`, `POST /api/auth/register-driver`, `POST /api/auth/login`, `POST /api/auth/logout`, `GET /api/auth/me` |
| Rider | `GET /api/rider/quote?from=&to=`, `POST /api/rider/book`, `POST /api/rider/cancel`, `GET /api/rider/current`, `POST /api/rider/rate`, `GET /api/rider/history` |
| Driver | `POST /api/driver/online`, `POST /api/driver/offline`, `GET /api/driver/current`, `POST /api/driver/accept`, `POST /api/driver/reject`, `POST /api/driver/arrived`, `POST /api/driver/start`, `POST /api/driver/complete`, `GET /api/driver/history` |
| Admin | `GET /api/admin/pending-drivers`, `POST /api/admin/approve`, `POST /api/admin/reject`, `GET /api/admin/drivers?q=&minRating=&maxRating=`, `GET /api/admin/rides?status=`, `POST /api/admin/road`, `POST /api/admin/undo`, `GET /api/admin/analytics`, `GET /api/admin/live`, `GET /api/admin/leaderboard`, `POST /api/admin/demo/drivers`, `POST /api/admin/demo/rides`, `POST /api/admin/demo/speed` |
| Public / Lab | `GET /api/map`, `GET /api/search?q=`, `GET /api/dryrun/dijkstra?from=&to=`, `GET /api/ds/snapshot?table=&prefix=`, `GET /api/lab/trace?after=` |

## Screenshots

_Add screenshots of the rider booking, the driver offer, the admin roads page and the DS Lab here._

## Folder structure

```
backend/
  include/   httplib.h, json.hpp (third-party, only for HTTP and JSON)
  ds/        Graph, MinHeap, LinkedQueue, HashTable, Trie, AVLTree, LinkedList, Stack
  core/      Models, Accounts, RideSystem (+ RideActions, RoadControl, DemoTools), Storage,
             Dijkstra, BFS, CityMap, SurgeEngine, DSTrace, TraceLog
  api/       Server (routes) + AuthRoutes, RiderRoutes, DriverRoutes, AdminRoutes, LabRoutes, LabSnapshot, Views, JsonUtil
  main.cpp
frontend/
  index.html, rider.html, driver.html, admin.html, lab.html
  css/       base.css + one small file per page
  js/common/ api.js, auth.js, areasearch.js, citymap.js
  js/        rider.js, driver.js, admin/*.js, lab/*.js
data/        karachi_map.json (+ users/drivers/rides/roads.json created by the server)
tests/       test_main.cpp (console test runner)
docs/        COMPLEXITY.md, DRY_RUNS.md, EDGE_CASES.md
build.bat, Makefile
```
