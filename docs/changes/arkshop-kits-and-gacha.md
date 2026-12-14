# ArkShop: empty kits and Gacha resources

**Plugin:** ArkShop · **Category:** bug fixes and addition · **Since:** 1.82, Gacha list form after 1.82

## Kits that give nothing

A kit with no `Items`, `Dinos` or `Commands` used to be bought or redeemed for nothing. It's now reported when the config loads, and buying or redeeming it gives ConfigError before any points are taken or a use is spent.

## `GachaResources`

`GachaResources` on a Gacha (shop item or kit dino) replaces its resource slots: slot 1 is its very rare or rare resource, then two uncommon, then three common.

- **List form (recommended):** `[ { "Blueprint": "...", "Quantity": 60 }, ... ]` fills the slots in the order written.
- **Object form (older):** `{ "Blueprint'...'": 60, ... }` still works, but fills the slots in alphabetical order of the blueprint paths, because the config parser keeps object keys sorted.
- Bad entries are skipped with a log line that names the entry and the reason (no blueprint or quantity, not a number, out of the `float` range, blueprint not found), instead of failing after the player has paid.
- More valid entries than the Gacha has slots are reported; the extra entries are ignored.

## How to verify it yourself

Run on a test server, never live, with a copy of your database or a fresh one. Our runs used ASA game builds 97.21 to 101.26 with AsaApi 2.11 (this fork's builds); the steps hold on any build where the functions involved are unchanged.

1. **Empty kit:** add a kit with no `Items`, `Dinos` or `Commands`, reload. A warning names it. `/buykit` and `/kit` give ConfigError, and no points or uses are taken.
2. **Gacha:** add a Gacha shop item with `"GachaResources"` containing one entry with a blueprint that doesn't exist, one with a text amount, and one valid entry. Buy it. The Gacha spawns, and the ArkShop log has one "Skipping GachaResources entry" line per bad entry, naming it and the reason. Both the list form and the older object form are accepted.

## Testing

Empty kit: warning on load, ConfigError on purchase before any points are taken. Gacha: bought with bad entries in both forms; the Gacha is given and each bad entry is skipped with its reason. See [TESTING.md](../../TESTING.md#arkshop).
