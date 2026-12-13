# Testing

How the ArkShop and Permissions changes in this fork were tested. Updated 2 December 2026.

Every build runs on a separate ASA test server before it goes live, with the live cluster's mods and full plugin set: ArkShopUI, a Tip4serv web store, and third-party plugins built against older API headers. Where a change fixes a crash or wrong result, it was reproduced on the official release build first. The full environment (game build, API build, every plugin and its version) is in the AsaApi fork's [TESTING.md](https://github.com/bushome/AsaApi/blob/master/TESTING.md).

Both plugins, ArkShop 1.82 and Permissions 1.21, run on the live cluster.

## ArkShop

### Fixes (#26), official 1.81 build vs this change

Test server, API 2.11, SQLite and MariaDB:

| Case | Official 1.81 | This change |
|---|---|---|
| Overflowing amount on `/buy`, `/buykit`, `/sell` | Goes through at the wrong price or payout | Refused, nothing changes |
| Amount above `MaxAmountPerCommand` | Accepted | "The amount can't be higher than 1000" |
| Normal buy, kit buy and sell | Work | Work, same points |
| `ArkShop.Reload` with a syntax error, then a chat command | No reply | Normal reply, old settings kept |
| `config.json` missing at boot | Server crashes at `InitGame` | Boots, ArkShop logs that it is inactive |
| Database unreachable at boot | Server crashes at `InitGame` | Boots, ArkShop logs that it is inactive |

The rest of #26 (atomic spending, bound MySQL parameters, kit data safety, refunds, crash guards) was tested in two ways.

**Off Windows**, the database layer was compiled with g++ and run against MariaDB 10.11 with Connector/C 3.4.11 built from source, under three `sql_mode` settings:
- an id with `'` and `\` round-trips, and an injection string matches nothing;
- an unknown player reads as 0;
- the conditional spend allows the exact balance and refuses overspending;
- a 128 KB kit JSON and UTF-8 names round-trip;
- a missing table fails cleanly;
- TLS settings were checked with and without TLS on the server.

The kit logic, the command guard and the Discord payload were tested the same way.

**In game:** normal buying, selling, kits and trades, and the corrupt-kit case (`Your kit data couldn't be read` with the row left unchanged). The ASE port of the same code went through the full 35-case list in the [ASE-Plugins fork](https://github.com/bushome/ASE-Plugins/blob/master/TESTING.md).

### 1.82 additions (#27)

| Change | How | Result |
|---|---|---|
| Explorer notes for non-admin players | Lost Colony server: single notes, a global set, the Lost Colony set and Dear Jane; a misspelled set | All unlock; the misspelled set gives ConfigError |
| Sell entries with `Gives` and `Commands` | In chat and from the ArkShopUI window, as a non-admin player | Items given; commands run as admin and admin is removed afterwards |
| Kits that give nothing | Such a kit in the config, reload, then buy and redeem | Warning on load; ConfigError on purchase, before any points are taken |
| `GachaResources` entries with a bad blueprint or amount | Gacha bought with an unknown blueprint, a text amount and an out-of-range amount (object form) | Gacha given; each bad entry skipped with its own log line |
| `GachaResources` list form | Gacha bought with the list form: an unknown blueprint, an entry without a Quantity and an entry that isn't an object | Gacha given; each bad entry skipped with its position and reason |
| nlohmann/json 3.12.0, build warnings | Clean build; the full plugin set rebuilt and run | All 28 plugins of the test server at the time loaded; buy, sell, redeem and a Tip4serv order worked |

## Permissions

### Fixes (#25)

| Case | How | Result |
|---|---|---|
| `RemoveGroup` crash | Official build: `Permissions.AddGroup ZTest`, then `Permissions.RemoveGroup ZTest` over RCON | Official: crash (unhandled C++ exception). Fixed: group removed |
| Group names with `,` or `;` | Create one | Refused |
| Missing or broken `config.json` | Boot with the file renamed, then restored and reloaded | Runs on defaults, server boots, reload works afterwards |
| MariaDB connection, writes and cross-server sync | Against the live database | Passed |
| MariaDB read failures during a sync (groups and players) | Separate test database | Current groups kept instead of being emptied |
| Escaping | A group named `O'Test` | Works |
| SQLite regression | ListGroups, admin auto-add, ArkShop pack access | Passed |

Not applicable here: tribe groups in `/groups`, since this cluster doesn't use tribe permissions.

### 1.21 follow-ups (#27)

On SQLite (fresh database) and MySQL:
- admin auto-add into `Admins`;
- extending a timed group (1 h + 1 h + 1 h with a 1 h delay gives 3 h);
- expiry and delayed activation;
- player and tribe groups shown and hidden in the ArkShopUI window;
- groups kept across a restart.

All passed.

## Not covered

- ArkShop with the official ArkShopUI: it does not load next to a locally built `ArkShop.dll` (error 1114), so the window tests used the open-source ArkShopUI replacement (https://github.com/bushome/ArkShopUI).
- Trades between two real players on different maps; the same-map and offline paths were tested.
