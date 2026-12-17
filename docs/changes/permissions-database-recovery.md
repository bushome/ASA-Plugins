# Permissions: database outage recovery and administrator notices

**Plugin:** Permissions · **Category:** resilience and bug fixes · **Released:** [1.22.0, 17 December 2026](https://github.com/bushome/ASA-Plugins/releases/tag/Permissions-v1.22.0)

## Problems and changes

- A database connection failure during startup no longer needs a game-server restart to recover. Valid configurations can reconnect automatically when MariaDB becomes available.
- Failed table reads or a broken connection during operation leave the last successful permissions snapshot in place (or an empty cache if there has never been a successful sync).
- Recovery is not declared solely because a connection is established. The group, player and tribe tables must all synchronize successfully and the resulting snapshot must be applied.
- Administrators receive a red in-game outage notice after client readiness. `/groups` shows the database failure and outage start time; write commands refuse changes with an explanation during the outage.
- A valid restored database resumes synchronization and permission writes without restarting the game server.

This release also includes [RAII ownership, first-login and reload fixes](permissions-ownership-and-login.md) and [SQLite durability changes](permissions-timed-groups-and-admins.md). A missing or invalid configuration is still handled separately from a temporary database outage.

## Testing

On the ASA test server on 16–17 December 2026, the maintainer tested service unavailability at boot and recovery, isolated missing tables during operation and at boot, cached groups and timed rewards, administrator login notice, refused writes during the outage and successful writes after restoring the database. The final SQLite smoke test confirmed existing-data startup and a successful group creation. A separate restart after that new group was created was not performed. See [TESTING.md](../../TESTING.md#mariadb-outage-recovery-1617-december-2026).
