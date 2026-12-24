# Changes in this fork

Each change made in this fork to **ArkShop** and **Permissions** has a page here: the problem, what changed, what it means for server owners, and how it was tested. The repository [README](../../README.md) lists them in short; [TESTING.md](../../TESTING.md) has the test environment and the full results.

The latest published releases are [ArkShop 1.83](https://github.com/bushome/ASA-Plugins/releases/tag/ArkShop-v1.83) and [Permissions 1.22.0](https://github.com/bushome/ASA-Plugins/releases/tag/Permissions-v1.22.0), both dated 17 December 2026. The historical labels “after 1.82” and “after 1.21” refer to follow-up work included in these releases; see the individual test records for any remaining verification.

New changes get a page here when they are added. The [2.0 consolidated changelog](asa-plugins-2.0.md) collects the independently maintained ArkShop and Permissions baseline, installation notes and final release checks.

## ArkShop

- [Amount overflow and `MaxAmountPerCommand`](arkshop-amount-limits.md)
- [Config reload, startup and unload](arkshop-config-and-startup.md)
- [Points, kit data and trades in the database](arkshop-database-and-trades.md)
- [Database outages (2.1)](arkshop-database-outages.md)
- [Explorer notes from items and kits](arkshop-explorer-notes.md)
- [Sell entries that give items or run commands](arkshop-sell-rewards.md)
- [Empty kits and Gacha resources](arkshop-kits-and-gacha.md)
- [Stacked timed rewards and kit-purchase capacity (1.83)](arkshop-timed-rewards-and-kit-capacity.md)

## Permissions

- [`RemoveGroup` crash on SQLite](permissions-removegroup-crash.md)
- [Cluster sync](permissions-sync.md)
- [SQL escaping, group names, callbacks and `/groups`](permissions-safety.md)
- [Startup, config and the worker thread](permissions-startup-and-config.md)
- [Timed groups, admin auto-add and SQLite commits](permissions-timed-groups-and-admins.md)
- [First logins, resource ownership and reload](permissions-ownership-and-login.md)
- [Database outage recovery and administrator notices (1.22.0)](permissions-database-recovery.md)

## Both plugins

- [Bundled libraries and build](libraries-and-build.md)
