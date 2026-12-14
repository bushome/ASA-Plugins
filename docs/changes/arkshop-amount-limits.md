# ArkShop: amount overflow and `MaxAmountPerCommand`

**Plugin:** ArkShop · **Category:** bug fix (security) · **Since:** 1.82

## Problem

`/buy`, `/buykit` and `/sell` multiplied the configured price and item count by the amount the player typed, in 32-bit. A large enough amount wrapped around, so a purchase could cost almost nothing and a sale could pay far more points than the items were worth. Any player could do this from chat, and `Store::Buy` is exported, so the shop UI path was affected too.

## Change

- Prices and quantities are multiplied in 64-bit, and the command is refused if the result doesn't fit in an `int`. For `/buy`, every item's quantity is checked before any points are taken.
- New setting `General.MaxAmountPerCommand` (default 1000) limits the amount for `/buy` (type `item`), `/buykit` and `/sell`. New message `AmountTooHigh`; a built-in text is used if a server's config doesn't have it yet.

## Reproduction

Full reproduction steps will be published here on 13 January 2027. Until then, the problem is described in general terms only, because every server still running the official build (ArkShop 1.81) can be exploited by any player. The maintainers were notified on the original pull request.

## How to verify it yourself

Run on a test server, never live, with a copy of your database or a fresh one. Our runs used ASA game builds 97.21 to 101.26 with AsaApi 2.11 (this fork's builds); the steps hold on any build where the functions involved are unchanged.

The limit itself (the overflow steps are in the Reproduction section above):

1. Keep `General.MaxAmountPerCommand` at its default (1000).
2. `/buy <item id> 1001`: refused with "The amount can't be higher than 1000", no points taken.
3. `/buy <item id> 2`: works, and the balance changes by twice the price.

## Testing

Against the official 1.81 build on a test server (SQLite and MariaDB): an overflowing amount on `/buy`, `/buykit` and `/sell` went through at the wrong price or payout on 1.81 and is refused with nothing changed on this build; an amount above the limit is refused with "The amount can't be higher than 1000"; normal purchases and sales cost and pay the same points as before. See [TESTING.md](../../TESTING.md#arkshop).
