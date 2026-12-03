# Demo accounts

All accounts log in with phone number and password.

| Role | Name | Phone | Password | Vehicle | Home area (road km from Saddar) | State |
|---|---|---|---|---|---|---|
| Admin | Admin | `admin` | `admin123` | - | - | built in |
| Rider | Ali Khan | `03001111111` | `ali123` | - | - | active |
| Driver | Usman Ali | `03002222221` | `driver123` | Bike, Honda CD 70, KHI-2211 | Lyari (4.8 km) | approved |
| Driver | Bilal Ahmed | `03002222222` | `driver123` | Mini, Suzuki Alto, KHI-2222 | Tariq Road (4.9 km) | approved |
| Driver | Hamza Siddiqui | `03002222223` | `driver123` | AC, Toyota Corolla, KHI-2233 | Clifton (6.0 km) | approved |
| Driver | Omar Farooq | `03002222224` | `driver123` | Mini, Suzuki Cultus, KHI-2244 | Bahadurabad (6.2 km) | pending, in the approval queue |

A request only reaches drivers of the same vehicle type, so Omar is a second Mini driver: after the admin approves him, a Mini request from Saddar reaches both Bilal and Omar, and both can bid.

All home areas are inside the 8 km search radius around Saddar.

## Restore the clean demo data

`data/demo/` holds a copy of the data files right after seeding (no rides, Omar still pending).

1. Stop the server (Ctrl+C in its window).
2. Run `restore_demo.bat` (in PowerShell: `.\restore_demo.bat`).
3. Start the server again with `build.bat run`.

To clear only the rides and keep the accounts as they are, use Admin → Settings → Reset demo data instead.
