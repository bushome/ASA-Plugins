# Testing

How the ArkShop and Permissions changes in this fork were tested. Updated 17 December 2026.

Every build runs on a separate ASA test server before it goes live, with the live cluster's mods and full plugin set: ArkShopUI, a Tip4serv web store, and third-party plugins built against older API headers. Where a change fixes a crash or wrong result, it was reproduced on the official release build first. The full environment (game build, API build, every plugin and its version) is in the AsaApi fork's [TESTING.md](https://github.com/bushome/AsaApi/blob/master/TESTING.md).

ArkShop 1.82 and Permissions 1.21 were the preceding live-cluster versions. [ArkShop 1.83](https://github.com/bushome/ASA-Plugins/releases/tag/ArkShop-v1.83) and [Permissions 1.22.0](https://github.com/bushome/ASA-Plugins/releases/tag/Permissions-v1.22.0) were published on 17 December 2026 after the ASA test-server checks recorded below. Publication itself is not a separate production regression test.

## ArkShop

### Fixes, official 1.81 build vs this fork

Details: [amount limits](docs/changes/arkshop-amount-limits.md), [config and startup](docs/changes/arkshop-config-and-startup.md), [database and trades](docs/changes/arkshop-database-and-trades.md).

Test server, API 2.11, SQLite and MariaDB:

| Case | Official 1.81 | This change |
|---|---|---|
| Overflowing amount on `/buy`, `/buykit`, `/sell` | Goes through at the wrong price or payout | Refused, nothing changes |
| Amount above `MaxAmountPerCommand` | Accepted | "The amount can't be higher than 1000" |
| Normal buy, kit buy and sell | Work | Work, same points |
| `ArkShop.Reload` with a syntax error, then a chat command | No reply | Normal reply, old settings kept |
| `config.json` missing at boot | Server crashes at `InitGame` | 1.82: boots, ArkShop logs that it is inactive. After 1.82: retest pending (the plugin now reports the error and doesn't load) |
| Database unreachable at boot | Server crashes at `InitGame` | 1.82: boots, ArkShop logs that it is inactive. After 1.82: retest pending |

The rest of these fixes (atomic spending, bound MySQL parameters, kit data safety, refunds, crash guards) was tested in two ways.

**Off Windows**, the database layer was compiled with g++ and run against MariaDB 10.11 with Connector/C 3.4.11 built from source, under three `sql_mode` settings:
- an id with `'` and `\` round-trips, and an injection string matches nothing;
- an unknown player reads as 0;
- the conditional spend allows the exact balance and refuses overspending;
- a 128 KB kit JSON and UTF-8 names round-trip;
- a missing table fails cleanly;
- TLS settings were checked with and without TLS on the server.

The kit logic, the command guard and the Discord payload were tested the same way.

**In game:** normal buying, selling, kits and trades, and the corrupt-kit case (`Your kit data couldn't be read` with the row left unchanged). The ASE port of the same code went through the full 35-case list in the [ASE-Plugins fork](https://github.com/bushome/ASE-Plugins/blob/master/TESTING.md).

### 1.82 additions and later changes

Details: [explorer notes](docs/changes/arkshop-explorer-notes.md), [sell rewards](docs/changes/arkshop-sell-rewards.md), [kits and Gacha](docs/changes/arkshop-kits-and-gacha.md).

| Change | How | Result |
|---|---|---|
| Explorer notes for non-admin players | Lost Colony server: single notes, a global set, the Lost Colony set and Dear Jane; a misspelled set | All unlock; the misspelled set gives ConfigError |
| Sell entries with `Gives` and `Commands` | In chat and from the ArkShopUI window, as a non-admin player | Items given; commands run as admin and admin is removed afterwards |
| Kits that give nothing | Such a kit in the config, reload, then buy and redeem | Warning on load; ConfigError on purchase, before any points are taken |
| `GachaResources` entries with a bad blueprint or amount | Gacha bought with an unknown blueprint, a text amount and an out-of-range amount (object form) | Gacha given; each bad entry skipped with its own log line |
| `GachaResources` list form | Gacha bought with the list form: an unknown blueprint, an entry without a Quantity and an entry that isn't an object | Gacha given; each bad entry skipped with its position and reason |
| nlohmann/json 3.12.0, build warnings | Clean build; the full plugin set rebuilt and run | All 28 plugins of the test server at the time loaded; buy, sell, redeem and a Tip4serv order worked |

### After 1.82 (13 December 2026)

On the test server with the merged source:

| Check | Result |
|---|---|
| Both plugins load | Passed |
| Buying, kits, trades, timed rewards | Passed |
| Explorer notes from shop items (single note and sets) | Passed |
| `ArkShop.Reload` | Passed |
| ArkShopUI with the pinned export ordinals | Loads, shows points and purchases |
| Gacha with bad `GachaResources` entries, object and list form | See the 1.82 table above |
| Permissions: extending an active timed group | Adds exactly the new duration |

### Timed rewards and kit capacity (16 December 2026)

Release: [ArkShop 1.83](https://github.com/bushome/ASA-Plugins/releases/tag/ArkShop-v1.83). [Change details](docs/changes/arkshop-timed-rewards-and-kit-capacity.md).

On the ASA test server, with stacked rewards enabled:

| Case | Result |
|---|---|
| Two matching timed-reward groups paying 10 and 20 points | One award of 30 points |
| Two rewards of 1,073,741,824 each (sum exceeds INT_MAX) | No award; point balance unchanged |
| Restore the valid reward values | Point awards resumed |
| Kit count starting at 2,147,483,646; buy one twice | First purchase added one; second refused, with no change to the point balance during refusal |

## Permissions

### Fixes

Details: [RemoveGroup crash](docs/changes/permissions-removegroup-crash.md), [sync](docs/changes/permissions-sync.md), [safety](docs/changes/permissions-safety.md), [startup and config](docs/changes/permissions-startup-and-config.md).

| Case | How | Result |
|---|---|---|
| `RemoveGroup` crash | Official build: `Permissions.AddGroup ZTest`, then `Permissions.RemoveGroup ZTest` over RCON | Official: crash (unhandled C++ exception). Fixed: group removed |
| Group names with `,` or `;` | Create one | Refused |
| Missing or broken `config.json` | Boot with the file renamed, then restored and reloaded | 1.21: runs on defaults, server boots, reload works afterwards. After 1.21: see the next section |
| MariaDB connection, writes and cross-server sync | Against the live database | Passed |
| MariaDB read failures during a sync (groups and players) | Separate test database | Current groups kept instead of being emptied |
| Escaping | A group named `O'Test` | Works |
| SQLite regression | ListGroups, admin auto-add, ArkShop pack access | Passed |

Not applicable here: tribe groups in `/groups`, since this cluster doesn't use tribe permissions.

### 1.21 follow-ups

Details: [timed groups, admin auto-add and SQLite commits](docs/changes/permissions-timed-groups-and-admins.md).

On SQLite (fresh database) and MySQL:
- admin auto-add into `Admins`;
- extending a timed group (1 h + 1 h + 1 h with a 1 h delay gives 3 h);
- expiry and delayed activation;
- player and tribe groups shown and hidden in the ArkShopUI window;
- groups kept across a restart.

All passed.

### After 1.21 (15 December 2026)

Details: [first logins, resource ownership and reload](docs/changes/permissions-ownership-and-login.md).

On the test server against a fresh MariaDB test database, logged in as an admin:

| Case | How | Result |
|---|---|---|
| Player who exists on another map, first login here | `ClusterSyncTime` 3600, row inserted by hand with `Default,TestGroup,` after boot, then log in | Before the fix: row overwritten with `Admins,`. Fixed: `/groups` shows Default, TestGroup and Admins; the row reads `Default,TestGroup,Admins,` |
| Brand-new player | Row deleted, server restarted, log in | One row, `Default,Admins,` |
| `Permissions.Reload` applies `ClusterSyncTime` | 3600 changed to 20, then reload | Syncs follow the new interval |
| Cross-server sync | Group added to the row in the database | Shows in `/groups` within one sync interval |
| Database missing during syncs | Test database renamed, then renamed back | Each failed read logged; groups kept; syncs resume afterwards without a restart |
| Connections refused, then allowed again | Test account locked, then unlocked | Syncs fail and keep the cache; after unlocking, syncs and `Permissions.Add` over RCON work without a restart |
| Broken `config.json` | Comma removed, then boot | Parse error and startup error logged; Permissions inactive; server boots and accepts logins; dependent plugins load and log that Permissions is missing; Permissions RCON commands aren't registered, so they get no reply |
| Shutdown | Several restarts during the tests | Clean |

### MariaDB outage recovery (16–17 December 2026)

Release: [Permissions 1.22.0](https://github.com/bushome/ASA-Plugins/releases/tag/Permissions-v1.22.0). [Change details](docs/changes/permissions-database-recovery.md).

On the ASA test server, using an isolated Permissions database for the table-availability checks:

| Case | How | Result |
|---|---|---|
| MariaDB unavailable at startup | Stop the service, boot the test server, then start the service | Server booted and Permissions recovered without a game-server restart |
| Writes after recovery | `Permissions.AddGroup RecoveryTest`, `Permissions.ListGroups`, `Permissions.RemoveGroup RecoveryTest` | Group added, listed and removed successfully; Admins, Default and TestGroup remained listed |
| Tables unavailable during a running game server | Rename the isolated `permissions_test` database, then wait for a sync | `/groups` displayed the table error and outage start time; cached Default, PatronT1 and Admins retained; ArkShop timed rewards continued |
| RCON write while tables unavailable | `Permissions.AddGroup RecoveryTest` | Refused with the outage reason |
| Admin login during a cold-start outage | Boot with the isolated database still renamed, then log in with the corrected ASA build | Red administrator outage notice displayed |
| Recovery after restoring tables | Restore the original database name, wait for synchronization and run `/groups` | Warning cleared; Default, PatronT1 and Admins shown; timed rewards continued |
| Final write after recovery | `Permissions.AddGroup RecoveryTest` | Successfully added group |

The rename test exposed a status bug: connection success alone previously cleared the outage state before table reads. The fix requires all three reads to succeed and the snapshot to be applied before declaring recovery. The admin notice is now sent by the game-thread timer after client readiness, rather than relying solely on the admin RPC. Both editions passed MSVC syntax checks and the focused simulated sync (10 checks) and admin-notice (9 checks) tests. The live results above apply to ASA only. An intervening test had a DLL loading failure (Win32 error 127) and a dependent DinoUtilities login crash. After correcting the deployed Permissions DLL, the tester confirmed DinoUtilities was re-enabled, login succeeded and the notice test passed. The exact offending deployment file was not independently verified.

### Final SQLite smoke test (17 December 2026)

The test server was restarted using SQLite with the final Permissions build. `/groups` showed Default and Admins, and `Permissions.AddGroup SQLiteTest` returned success. A separate restart after creating the new group was not performed; existing-data startup and a successful write were the scope of this final smoke test.

## Not covered

- Shop window tests used [ArkShopUI](https://github.com/bushome/ArkShopUI).
- Trades between two real players on different maps; the same-map and offline paths were tested.
