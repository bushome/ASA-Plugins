# Permissions: SQL escaping, group names, callbacks and `/groups`

**Plugin:** Permissions · **Category:** bug fixes · **Since:** 1.21

- **SQL escaping (MySQL):** values were pasted into queries inside `'...'`, so a `'` in a group or permission name broke the query. All queries escape their values.
- **Group names:** new group names can't contain `,` or `;`, which would corrupt the stored lists. Malformed timed entries are skipped instead of reading past the array.
- **Permission callbacks:** a flag on cached permissions was never initialised or set, so callback groups were dropped at random. It's replaced by a cache keyed by callback name. Callbacks marked to check online players only were skipped for everyone; now only offline players are skipped.
- **`/groups` and `PlayerGroups`** listed the tribe groups of every online player's tribe. They show only the requested player's own tribe.
- **Warnings:** tribe ids are parsed with range checks, so an out-of-range id is reported instead of silently wrapping; hour arguments go through a range-checked helper (0–87,600).
- Each group's permission list is parsed once per permission check instead of twice.

## How to verify it yourself

1. On MySQL: `Permissions.AddGroup O'Test` works (official: the query fails).
2. `Permissions.AddGroup A,B` or `A;B` is refused with a message.
3. `/groups` as a player in a tribe lists only their own tribe's groups.

The callback flag fix can't be shown on demand (the old behaviour depended on uninitialised memory); it was verified by reading the code.

## Testing

A group named `O'Test` works on MySQL. A new group name with `,` or `;` is refused with a message. Regression on SQLite: `ListGroups`, admin auto-add and ArkShop permission checks. Tribe groups in `/groups` weren't tested, because the test cluster doesn't use tribe permissions. See [TESTING.md](../../TESTING.md#permissions).
