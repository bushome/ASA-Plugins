# Permissions: cluster sync

**Plugin:** Permissions · **Category:** bug fixes · **Since:** 1.21, retry after 1.21

## Problems

- **A failed sync stripped every player's groups.** A read error during a sync returned an empty result, which then replaced the cache, so on MySQL a single network blip removed everyone's groups until the next good sync.
- **SQLite syncs stalled permission checks.** The new cache was built while holding the locks, so every permission check on the game thread waited for the full table read each sync interval.
- **Overlapping syncs** were queued behind each other.
- **Shared MySQL connection.** The sync on the worker thread used the same connection as the game thread, and the MySQL wrapper only locks while sending a query, not while reading its result.

## Change

- A failed sync keeps the current cache and logs the error. After 1.21, a failed sync is retried on the next timer tick instead of after a full `ClusterSyncTime`.
- The data is read first and swapped in, so permission checks don't wait for the read.
- At most one sync is queued or running.
- The sync uses its own MySQL connection.

## Testing

On a separate MariaDB test database, the groups table and then the players table were renamed during syncs: the error was logged, `ListGroups` and `PlayerGroups` kept answering from the cache, and the plugin recovered when the tables were restored. A change made on one server reached another within one `ClusterSyncTime`. The retry after 1.21 passed a regression run on the test server. See [TESTING.md](../../TESTING.md#permissions).
