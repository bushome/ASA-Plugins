# ArkShop: explorer notes from items and kits

**Plugin:** ArkShop · **Category:** addition · **Since:** 1.82, index checks after 1.82

## Change

Shop items and kits can unlock explorer notes for players who aren't admins:

- `"ExplorerNote"`: one note, as an index or a name (for example `DEARJANE_EXP_NOTE_1`).
- `"ExplorerNoteSet"`: one or more named sets from the config's `ExplorerNoteSets` section. The shipped config has sets generated from the game data, including the Lost Colony and Dear Jane notes.
- Notes are queued and given a few per second (`General.ExplorerNotesPerSecond`, default 10), because unlocking many notes at once can crash the client. A single note is shown to the player.
- Notes the server records per map (Lost Colony, Dear Jane) are listed in `PerMapExplorerNotes` and unlocked on the server; the rest are unlocked on the client.
- A player who goes offline keeps their queued notes until they are back on that server.

After 1.82: a note index must be a whole number in range; a note outside this server's list is skipped with a log line; the client profile is saved once, with the last global note of each step; the queue's timer goes through the same registration list as the rest of the plugin.

## How to verify it yourself

Run on a test server, never live, with a copy of your database or a fresh one. Our runs used ASA game builds 97.21 to 101.26 with AsaApi 2.11 (this fork's builds); the steps hold on any build where the functions involved are unchanged.

1. Add a shop item with `"ExplorerNote": <index>` and one with `"ExplorerNoteSet": "<set from ExplorerNoteSets>"`, reload, and buy both as a player who isn't an admin.
2. **Official:** nothing unlocks for a player who isn't an admin. **Fork:** the single note unlocks and is shown; the set unlocks a few notes per second.
3. On a Lost Colony or Dear Jane map, the per-map notes in `PerMapExplorerNotes` unlock as well.
4. A set name that doesn't exist gives ConfigError on purchase, before any points are taken.

## Testing

On a Lost Colony test server: single notes, a global set, the Lost Colony set and Dear Jane all unlock; a misspelled set gives ConfigError. After 1.82: items and kits that give notes, single notes and sets, passed again on the test server. See [TESTING.md](../../TESTING.md#arkshop).
