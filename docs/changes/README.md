# Changes in this fork

Each change made in this fork to **ArkShop** and **Permissions** has a page here: the problem, what changed, what it means for server owners, and how it was tested. The repository [README](../../README.md) lists them in short; [TESTING.md](../../TESTING.md) has the test environment and the full results.

"Since 1.82" or "Since 1.21" marks changes in those releases; "after" marks changes made since, which are in the source and in the next release.

New changes get a page here when they are added.

## ArkShop

- [Amount overflow and `MaxAmountPerCommand`](arkshop-amount-limits.md)
- [Config reload, startup and unload](arkshop-config-and-startup.md)
- [Points, kit data and trades in the database](arkshop-database-and-trades.md)
- [Explorer notes from items and kits](arkshop-explorer-notes.md)
- [Sell entries that give items or run commands](arkshop-sell-rewards.md)
- [Empty kits and Gacha resources](arkshop-kits-and-gacha.md)

## Permissions

- [`RemoveGroup` crash on SQLite](permissions-removegroup-crash.md)
- [Cluster sync](permissions-sync.md)
- [SQL escaping, group names, callbacks and `/groups`](permissions-safety.md)
- [Startup, config and the worker thread](permissions-startup-and-config.md)
- [Timed groups, admin auto-add and SQLite commits](permissions-timed-groups-and-admins.md)
- [First logins, resource ownership and reload](permissions-ownership-and-login.md)

## Both plugins

- [Bundled libraries and build](libraries-and-build.md)
