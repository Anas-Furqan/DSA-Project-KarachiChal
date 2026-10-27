# Edge Cases

Every API error comes back as `{ "ok": false, "error": "...", "code": "..." }` with status 400, 401, 403, 404 or 409. The server never crashes. An unexpected exception in a handler is caught and returned as a 500 JSON error. **Tested by** names unit tests in `tests/test_main.cpp`. "HTTP" means the case was also checked against the running server with a scripted flow.

## Accounts and login

| Case | How it is handled | Code / status | Tested by |
|---|---|---|---|
| Empty name, phone or password (or only spaces) | rejected before anything is saved | `MISSING_FIELD` 400 | `accounts_register_rider` |
| Name longer than 40 characters | rejected | `INVALID_NAME` 400 | `accounts_register_rider` |
| Phone not 10 to 13 digits (letters, dashes, too short) | rejected | `INVALID_PHONE` 400 | `accounts_register_rider` |
| Password shorter than 6 characters | rejected | `SHORT_PASSWORD` 400 | `accounts_register_rider` |
| Phone already used (by a rider or a driver) | one phone hash table holds both roles | `DUPLICATE_PHONE` 409 | `accounts_register_driver`, HTTP |
| Plate already used ("KHI-1234", "khi 1234" and "KHI1234" are the same) | plates are normalised before the hash lookup | `DUPLICATE_PLATE` 409 | `accounts_register_driver`, HTTP |
| Bad plate, unknown vehicle type, unknown home area | rejected | `INVALID_PLATE` / `INVALID_RIDE_TYPE` / `INVALID_AREA` 400 | `accounts_register_driver` |
| Wrong password, or unknown phone | the same message for both, so nobody can find out which phones exist | `INVALID_LOGIN` 401 | `accounts_login_and_sessions`, HTTP |
| Missing, made-up or logged-out token | session hash table lookup fails | `NOT_LOGGED_IN` 401 | `accounts_login_and_sessions`, HTTP |
| Token idle for more than 12 hours | removed when it is next used | `SESSION_EXPIRED` 401 | (code path in `Accounts::checkSession`) |
| Wrong role (rider token on a driver or admin route) | the role comes from the session | `FORBIDDEN` 403 | HTTP |
| Logging into the wrong portal (driver account on the rider page) | page shows "Wrong portal" and does not keep the token | – | browser |
| Passwords in the files | only a salted hash is stored (our own FNV-1a, 1000 rounds). Fine for a course project, not real security | – | `accounts_register_rider` |

## Driver approval and online status

| Case | How it is handled | Code / status | Tested by |
|---|---|---|---|
| Driver goes online before approval | refused | `NOT_APPROVED` 403 | `driver_online_rules`, HTTP |
| Rejected driver tries to go online | refused | `REJECTED` 403 | `driver_online_rules` |
| Approving or rejecting a driver twice | only PENDING drivers can be approved or rejected | `NOT_PENDING` 409 | `accounts_approval_queue`, HTTP |
| Approving a driver id that does not exist | | `DRIVER_NOT_FOUND` 404 | `accounts_approval_queue` |
| Driver goes offline during a ride | refused | `ON_RIDE` 409 | `full_trip_and_rating`, HTTP |
| Driver goes offline while holding an offer | the offer counts as rejected and goes to the next driver | 200 | `driver_online_rules` |
| Going online in an unknown area | | `INVALID_AREA` 400 | `driver_online_rules` |

## Booking and offers

| Case | How it is handled | Code / status | Tested by |
|---|---|---|---|
| Rider books while a ride is still active | refused | `ACTIVE_RIDE` 409 | `cancel_rules`, HTTP |
| Pickup equals drop, unknown area, unknown ride type | refused | `SAME_LOCATION` / `INVALID_AREA` / `INVALID_RIDE_TYPE` 400 | HTTP |
| Destination unreachable (roads blocked) | quote and booking refused | `UNREACHABLE` 409 | `road_block_cancels_unreachable_trip` |
| No free driver of that type | **not an error**: the ride waits in the FIFO waiting queue | 200 | `waiting_queue_served_when_driver_online` |
| A driver in the candidate heap goes offline or takes another ride | skipped when popped (lazy deletion) | – | `offer_skips_unavailable_driver` |
| Every candidate rejects | the ride joins the waiting queue | – | `offer_skips_unavailable_driver` |
| Driver ignores an offer | OFFER_TIMEOUT event after 30 s, then the next driver gets it | – | `offer_timeout` |
| Accepting an offer that already timed out or was given to someone else | | `NO_OFFER` / `OFFER_EXPIRED` 409 | `offer_timeout`, `offer_nearest_then_next` |
| Two actions on the same ride at the same time (accept twice, cancel and accept together) | every request holds the server mutex, so actions run one after another and the second sees the new state | `NO_OFFER` / `WRONG_STATE` 409 | `offer_nearest_then_next`, `full_trip_and_rating` |
| A rejected driver | is never offered the same ride again (declined list) | – | `offer_nearest_then_next` |
| A driver becomes free (online or trip done) while rides wait | the first waiting ride he can take is dequeued and offered | – | `waiting_queue_served_when_driver_online` |

## Trip steps

| Case | How it is handled | Code / status | Tested by |
|---|---|---|---|
| "Arrived" before the car reached the pickup / "Complete" before the drop | refused, because the button only works after the reached event | `NOT_THERE_YET` 409 | `full_trip_and_rating` |
| Steps out of order (start before arrived, complete twice) | refused | `WRONG_STATE` 409 | `full_trip_and_rating` |
| Rider cancels after the driver arrived | only WAITING and ASSIGNED can be cancelled | `CANCEL_NOT_ALLOWED` 409 | `full_trip_and_rating`, HTTP |
| Cancel with no active ride | | `NO_ACTIVE_RIDE` 409 | `cancel_rules` |
| Rider cancels while an offer is out, or after a driver accepted | the driver is freed and can serve the waiting queue | 200 | `cancel_rules` |
| Rating outside 1 to 5, rating someone else's ride, rating an unfinished ride, rating twice | refused | `INVALID_RATING` 400 / `RIDE_NOT_FOUND` 404 / `NOT_COMPLETED` 409 / `ALREADY_RATED` 409 | `full_trip_and_rating`, HTTP |
| Old events in the heap after a ride changed (cancelled, re-routed, accepted) | each ride has a version number, and events with an old version are ignored when popped | – | `road_block_reroutes_and_undo` |

## Roads and undo

| Case | How it is handled | Code / status | Tested by |
|---|---|---|---|
| Traffic factor 0, negative, above 3, or not a number | only 1 to 3 is accepted | `INVALID_TRAFFIC` 400 | `road_validation` |
| Road that does not exist | | `ROAD_NOT_FOUND` 404 | `road_validation` |
| Blocking an already blocked road, or setting the same traffic again | no change and nothing pushed on the undo stack | 200 | `road_block_reroutes_and_undo`, `road_validation` |
| Road blocked under a moving car | the car finishes its current road, then gets a new Dijkstra route | – | `road_block_reroutes_and_undo` |
| Destination cut off during a trip | ride cancelled with "Destination unreachable due to road block", driver freed | – | `road_block_cancels_unreachable_trip` |
| Driver cut off from the pickup | driver freed, ride offered to the other drivers | – | (code path in `RideSystem::reroute`) |
| Undo with an empty stack | | `NOTHING_TO_UNDO` 409 | `road_block_reroutes_and_undo`, HTTP |

## Data files

| Case | How it is handled | Tested by |
|---|---|---|
| File missing | starts empty and creates the file | `storage_missing_file` |
| File is not valid JSON (for example, a broken line) | copied to `file.json.bad`, started empty, warning printed | `storage_corrupted_file`, `accounts_bad_data_files`, `corrupted_rides_file` |
| File is JSON but not an array | same as invalid | `storage_corrupted_file` |
| Record with missing or wrong fields | skipped and logged, the rest still loads | `accounts_bad_data_files` |
| Duplicate id, phone or plate | the first one is kept | `accounts_bad_data_files` |
| Crash while saving | data is written to `file.json.tmp` first and then renamed. If only the `.tmp` exists on startup, it is used | `storage_recovers_tmp_file` |
| Server restarts during a ride | finished data is restored. Rides that were still running become CANCELLED ("Server restarted") and drivers come back OFFLINE | `restart_keeps_data` |
| Traffic / block state | saved in `roads.json` and applied on startup | `roads_survive_restart` |

## Data structures

| Case | How it is handled | Tested by |
|---|---|---|
| popMin / peek on an empty heap, pop on an empty stack, dequeue on an empty queue | return `false`, never undefined behaviour | `heap_empty_and_single`, `stack_empty_and_large`, `queue_case3_empty_and_single` |
| Large input | 10,000 heap pushes, queue items, hash inserts (with rehash), list items and stack pushes. 1,000 AVL keys | `*_large*`, `hash_rehash_10k` |
| Many hash collisions | a table with 1 bucket still works and rehashes | `hash_many_collisions` |
| AVL duplicate ratings | key is (rating, driver id), so ties are unique. An exact duplicate is rejected | `avl_duplicate_ratings` |
| AVL range query with min > max or an empty tree | returns 0 results | `avl_range_query` |
| Graph self-loop, duplicate road, zero or negative km | `addEdge` returns -1 | `graph_rejects_bad_edges` |
| Trace too long | capped at 200 entries per request, and the Lab log keeps the latest 400 | `trace_cap` |
| Empty search, 500-character search, special characters | empty list, not an error | `trie_edge_inputs` |

## Frontend

- Every request goes through one `fetch` wrapper. Errors are shown as toasts with the server's message.
- If the server is down, a "Server not running" banner appears with a Retry button.
- Buttons are disabled with a spinner while their request is running.
- The forms are checked before sending (fields filled, area picked from the list), but the backend is still the source of truth.
- Sessions live in `sessionStorage`, so the rider, driver and admin pages can be logged in at the same time in three tabs. A 401 sends that tab back to its login form.
