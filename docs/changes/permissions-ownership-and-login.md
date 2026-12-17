# Permissions: first logins, resource ownership and reload

**Plugin:** Permissions · **Category:** bug fixes and behaviour · **Since:** after 1.21

## Problems

- **An admin could lose every other group on their first login on a map.** When a player who isn't in the map's cache is added to a group, Permissions first adds the player, then writes the new group list. Adding the player assumed they were new. If their row already existed, because they had played on another map in the cluster that this map hadn't synced yet, the INSERT failed on MySQL and the group list was built from an empty cache. The UPDATE that followed replaced every group they had with the one being added. The admin auto-add takes this path on an admin's first login, so the admin was left with `Admins` only, in the database as well as on that map. On SQLite the same path inserted a second row, and the UPDATE then overwrote both rows the same way. This is in upstream 1.21 as well.
- **First logins wrote to the database on the game thread.** A player not yet in the cache was inserted during login: a MariaDB round trip while the server waits. If the player already existed from another map, the insert failed and they had no groups until the next sync, up to `ClusterSyncTime` later.
- **`Permissions.Reload` didn't apply `ClusterSyncTime`.** It reported success but kept the old interval until a restart.
- **Hooks, commands and the worker thread had no owner.** Each was registered and removed by hand. A failure partway through startup left some of them registered, and the thread pool's threads could outlive the plugin.

## Change

- Adding a player who isn't in the cache now creates their row only if it's missing, then loads whatever is in it. A group added straight afterwards goes on top of the groups they already have.
- The login hook no longer touches the database. It queues the player, and the sync thread creates the row if it's missing, reads it back and adds it to the cache. A player who exists elsewhere in the cluster gets their groups within moments of logging in.
- `Permissions.Reload` applies `ClusterSyncTime`, with the same 20-second minimum. The database settings are still read only at startup.
- Hooks, commands, the timer and the sync thread are owned by one object, built in full at startup and released in reverse order on unload, following the RAII rules in the [development standards](https://github.com/bushome/standards). If startup fails, whatever was already registered is removed again. Permissions then stays loaded but inactive, and every exported function reports that it isn't running instead of touching a missing database.
- The worker thread pool is replaced by a single sync thread that waits for work and stops cleanly. With MySQL it has its own connection, which it closes before it exits. Both MySQL connections time out reads and writes after 10 seconds, so a dead connection can't hold a thread indefinitely.

## What it means for server owners

- Admins keep their groups when they join a map for the first time.
- A first login doesn't wait on the database, and players arriving from another map have their groups straight away.
- Changing `ClusterSyncTime` takes effect with `Permissions.Reload`.
- No configuration changes are needed.

## How to verify it yourself

Run on a test server with a test database.

1. **Existing player, first time on this map:** raise `ClusterSyncTime` so no sync runs during the test, and start the server. Insert a row for an admin with `Default,TestGroup,`, then log in as that admin. **Fork:** `/groups` shows Default, TestGroup and Admins, and the row reads `Default,TestGroup,Admins,`. **1.21:** the row is overwritten with `Admins,`.
2. **New player:** delete the row, restart and log in. There is one row, reading `Default,Admins,` for an admin or `Default,` otherwise.
3. **Reload:** change `ClusterSyncTime` and run `Permissions.Reload`. Syncs follow the new interval.

## Testing

Passed on the ASA test server against a MariaDB test database on 15 December 2026. See [TESTING.md](../../TESTING.md#after-121-15-december-2026).
