# Viva script (7 minutes)

A click-by-click demo of one full ride with four browser windows, plus three Learning Mode dry runs: Dijkstra, the bid Min-Heap and the AVL tree. Accounts are in [DEMO_ACCOUNTS.md](DEMO_ACCOUNTS.md).

Numbers below (Rs 672, Rs 605, routes, km) are what the seeded demo data gives. They were checked with an automated run of this exact flow.

## Before the viva (10 minutes before)

1. Stop any old server (Ctrl+C in its window). Run `restore_demo.bat`, then `build.bat run`. In PowerShell type `.\restore_demo.bat` and `.\build.bat run`. Wait for `Open http://localhost:8080`.
2. The app needs internet (map tiles and the Tailwind, Leaflet, Alpine and Lucide CDNs). Check the projector machine is online. Keep a phone hotspot ready.
3. Open four Chrome windows. Each window keeps its own login (sessionStorage), so all four can be logged in at once. Type each URL fresh; don't duplicate a tab, because a duplicated tab copies the login.

| Window | URL | Log in as | Shows |
|---|---|---|---|
| A: Admin | `localhost:8080/admin.html` | `admin` / `admin123` | approvals, roads, rides, leaderboard |
| B: Rider | `localhost:8080/rider.html` | Ali Khan `03001111111` / `ali123` | booking, offers, live trip |
| C: Driver 1 | `localhost:8080/driver.html` | Bilal Ahmed `03002222222` / `driver123` | counter-offer, loses the ride |
| D: Driver 2 | `localhost:8080/driver.html` | Omar Farooq `03002222224` / `driver123` | pending at first, wins the ride |

4. Window A: **Settings** → **Demo speed** = `20` → **Save**. At speed 10 the drive alone takes about 4 minutes; at 20 it is about 2.
5. Window C (Bilal): the area box already says Tariq Road. Switch **online** now, so it isn't done on stage.
6. Window D (Omar) shows **Under review**. Leave it.
7. Layout: on a 1920×1080 projector, snap the four windows into corners (Win + arrow keys). On 1366×768, put B (Rider) and D (Omar) side by side and switch to A and C from the taskbar.
8. Light theme is easier to read on most projectors (sun/moon button at the top right of each page).

## The 7 minutes

| Time | Window | Click | Say |
|---|---|---|---|
| 0:00 | A | Landing page or Admin **Dashboard**. | "KarachiChal is a ride-hailing simulator in C++ on an 82-area Karachi road graph. The rider names a price and nearby drivers bid. No STL containers: every structure is our own." |
| 0:20 | A | Sidebar **Driver requests** → Omar's card → **Approve**. | "New drivers wait in a FIFO linked queue. Phone, plate and CNIC were checked for duplicates in O(1) with our hash table." |
| 0:35 | D | Omar's page switches by itself from *Under review* to the work area. The area box already says Bahadurabad: switch **online**. | "No refresh: the server pushes a change event (SSE) and the page updates in about 0.1 s." |
| 0:55 | B | Pickup: type `Sad` → **Saddar**. Drop: type `Gul` → **Gulshan-e-Iqbal**. | "Area search is a Trie: prefix lookup in O(length of prefix)." |
| 1:10 | B | **See prices** → keep **Mini** (~Rs 672). Set the offer to **605** (90%). | "The fare comes from the Dijkstra distance, 13.8 km. Offers below 80% of the estimate are refused." |
| 1:25 | B | **Find a driver**. | "Dijkstra from Saddar gives road distances to every area. A Min-Heap picks the nearest free Mini drivers inside 8 km." |
| 1:30 | C + D | The request card appears on both drivers at once. | "Bilal is 4.9 km away, Omar 6.2 km. Both are inside the radius." |
| 1:40 | C | Bilal: **+50** (sends Rs 655). | |
| 1:45 | D | Omar: **Accept at Rs 605**. | |
| 1:50 | B | Both offers are listed, **Omar Rs 605** on top with *cheapest*, then Bilal Rs 655. | "Offers live in a bid Min-Heap keyed by price, with ties broken by ETA, so the cheapest is always on top." |
| 2:00 | B | Omar's offer → **Accept**. | Point at Window C: "Bilal's card disappears at once and he is free again." |
| 2:10 | A | Sidebar **Roads** → click the road **Bahadurabad – Gulshan-e-Iqbal** on the map (it turns selected). Don't block it yet. | "This road is on the planned route." |
| 2:20 | B | Learn → **Min-Heap (bids)** → **Dry run step by step** → **Use small example** → **Bid case 1: equal prices** → **Play**. | While the car drives: "Four bids arrive. Each push sifts up. Sana and Omar both offer Rs 600, and Sana wins the tie because her ETA is shorter. Final order: Sana 600, Omar 600, Bilal 650, Usman 700. The same code ran our real bids a minute ago." Close the player (X). |
| 3:00 | D | When the button turns active: **I have arrived** → **Start trip**. | |
| 3:05 | A | Straight after Start trip: **Block road**. | |
| 3:08 | B + D | The route redraws: Saddar → Bahadurabad → Liaquatabad → Lucky One Mall → Gulshan-e-Iqbal. | "The car finishes the road it is on, then Dijkstra runs again from the next junction without the blocked edge. A BFS reachability check runs first, so a cut-off destination is cancelled cleanly instead of failing." |
| 3:20 | A | **Undo last change**. The road opens and the badge drops to 0 changes. | "Every road change pushes the old state on a stack. Undo pops it, so the last change is undone first." |
| 3:30 | B | Learn → **Dijkstra** → **Dry run step by step** → **Use small example** → **Case 1: A → F** → **Next** a few times, then **Play**. | "Green is the node just popped from the heap; the right-hand table is the distance array. A → C → B → D → E → F, 13 km, 9 pops, 3 of them stale entries skipped. **Case 2: D-E blocked** is exactly what we just did on the real map." Close the player. |
| 4:50 | D | When active (the trip takes about 110 s after the detour): **Complete trip**. | |
| 4:55 | B | Rate **5 stars**. | |
| 5:00 | D | Rate the rider **4 stars**. TODAY shows Rs 605, Trips 1. | |
| 5:05 | A | Sidebar **Rides** → ride #1001 **Details**. | "Route, every bid, and both ratings." Close. |
| 5:20 | A | Sidebar **Leaderboard**: Omar Farooq ★ 5.00. | "Ratings are keys in an AVL tree. An in-order walk gives the top 10 without sorting." |
| 5:30 | A | Learn → **AVL Tree** → **Highlight** next to *Admin → Leaderboard* (the table gets a spotlight). Then **Dry run step by step** → **Use small example** → **Case 3: LR** → **Play**. | "Higher ratings go left. Insert 1.00, 3.00, then 2.00: the root 1.00 gets balance +2 and its left child leans right, the left-right case. A left rotation at 3.00, then a right rotation at 1.00, makes 2.00 the root. Height stays O(log n), so insert, delete and the top-10 walk stay fast." |
| 6:20 | A | Optional: in the player, **Use live data** → range `4.0` to `5.0` → **Run**. | "This is the range query behind the Drivers rating filter: whole subtrees outside the range are skipped, O(log n + k)." |
| 6:40 | A | Close the player. | "Every structure here is our own C++: graph, Dijkstra, BFS, heaps, queue, stack, linked lists, hash table, trie and AVL. 97 unit tests, and each dry run is recorded from the real code." |
| 7:00 | | End. | |

If the car hasn't reached the pickup by 3:00, keep talking about the bid heap until **I have arrived** turns active. Block the road only after **Start trip**, while the car is still between Saddar and Bahadurabad (about 35 seconds at speed 20).

## The three dry runs at a glance

| Dry run | Where | Source and case | What to point at | Expected result (docs/DRY_RUNS.md) |
|---|---|---|---|---|
| Dijkstra | Rider window, Learn → Dijkstra | Small example, Case 1: A → F (Case 2 shows a blocked road) | the popped node, the distance table, the highlighted code line | A → C → B → D → E → F, 13 km, 9 pops, 3 stale (section 1) |
| Bid Min-Heap | Rider window, Learn → Min-Heap (bids) | Small example, Bid case 1: equal prices (Bid case 2 shows lazy deletion) | sift-up swaps, the tie at Rs 600 | Sana 600, Omar 600, Bilal 650, Usman 700 (section 6) |
| AVL tree | Admin window, Leaderboard → Learn → AVL Tree | Small example, Case 3: LR (Range 4.00 to 4.50 for the range query) | balance factors, the rotation | one LR rotation, root 2.00 (section 5) |

The player keys: **Next** and **Prev** step, **Play** runs at the speed slider, **Reset** goes back to step 0. Every dry run also has **Use live data**, which runs the same C++ code on the current city.

## If something goes wrong

| Problem | Fix |
|---|---|
| `ERROR: port 8080 is already in use` | An old server is still running. Close its window or run `taskkill /IM karachichal.exe /F`, then `build.bat run` again. |
| `build.bat` says the server is still running | Same as above. A running server locks `build\karachichal.exe`. |
| Data looks wrong after a rehearsal (Omar already approved, old rides) | Stop the server, `restore_demo.bat`, `build.bat run`, log in again. |
| A page looks frozen or out of date | Refresh it (F5). The login stays in the same window. |
| Map shows plain grey tiles | The tile server is unreachable, so the app falls back to OpenStreetMap; it still works. If nothing loads, check the internet. |
| The request expired before a driver answered (after 2 minutes) | On the rider page press **Send again +10%**. |
| Worst case, code broken | `git checkout demo-safe`, `build.bat clean`, `build.bat run`. |
