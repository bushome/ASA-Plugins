# Permissions: timed groups, admin auto-add and SQLite commits

**Plugin:** Permissions · **Category:** bug fixes and performance · **Since:** 1.21, timed-group rule refined after 1.21

## Timed groups

`Permissions.AddTimed` and `Permissions.AddTribeTimed` take a duration and an optional delay; the command's seconds-to-expiry already includes the delay. Extending a group that was still active added that whole value, so `AddTimed <id> <group> 24 12` on an active group extended it by 36 hours.

- A group that is already active is extended by the requested duration only.
- A group still waiting to activate keeps the old extension rule.
- An expired entry restarts with the requested delay.
- The syntax replies name the real commands and the group argument.

Both backends, players and tribes.

## Admin auto-add

When an admin logs in, Permissions adds them to `Admins`. This now goes through the public `AddPlayerToGroup`, so plugins subscribed to the group-updated callbacks are told, as they are for `Permissions.Add`. A failure is logged.

## SQLite commits

Group writes run on the game thread. With WAL journaling, `synchronous=NORMAL` avoids a flush to disk on every commit; the database stays consistent after a crash or power loss, and at most the last few commits can be lost. After 1.21, `NORMAL` is set only when WAL mode is actually active, because in the default journal mode it could corrupt the database on power loss.

## How to verify it yourself

Run on a test server.

1. **Timed groups:** `Permissions.AddTimed <id> <group> 1 0`, check `Permissions.PlayerGroups <id>`, then run the same command again while the group is active. The expiry moves later by 1 hour. **Official 1.2:** with a delay, for example `AddTimed <id> <group> 24 12` on an active group, the expiry moved by 36 hours.
2. **Admin auto-add:** log in as an admin who isn't in `Admins`: they're added, and a plugin subscribed to the group-updated callback is told.
3. **SQLite WAL:** `PRAGMA journal_mode;` on the database file (with DB Browser for SQLite or the `sqlite3` tool) reports `wal`.

## Testing

On SQLite (fresh database) and MySQL: admin auto-add into `Admins`; extending a timed group (1 h + 1 h + 1 h with a 1 h delay gives 3 h); expiry and delayed activation; groups kept across a restart. After 1.21, extending an active group added exactly the new duration on the test server. See [TESTING.md](../../TESTING.md#permissions).
