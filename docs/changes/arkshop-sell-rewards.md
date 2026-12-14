# ArkShop: sell entries that give items or run commands

**Plugin:** ArkShop · **Category:** addition · **Since:** 1.82, rollback after 1.82

## Change

A `SellItems` entry can give items (`"Gives"`, same fields as a shop item's `Items`) or run console commands (`"Commands"`) in exchange, with or without points (`Price` 0 is allowed when `Gives` is set). Commands run with temporary admin rights, which are removed afterwards.

After 1.82, a sale that can't be completed is rolled back:

- The sold quantity is checked before anything is removed. If a later stack can't be removed, the stacks already taken are restored and nothing is paid.
- If an item reward is only partly delivered, or the point credit is refused, the reward is taken back and the sold items are restored.
- Each command in a sell entry must set `"ExpectedOutput"`, the exact console response that confirms the reward. A command without it is refused before any items are removed; a wrong response or an exception rolls the sale back.
- The player is told the sale couldn't be completed and to check inventory and points before retrying.

Game effects already applied by a console command can outlast a failed sale. Use commands that tolerate another attempt.

## How to verify it yourself

Run on a test server, never live, with a copy of your database or a fresh one. Our runs used ASA game builds 97.21 to 101.26 with AsaApi 2.11 (this fork's builds); the steps hold on any build where the functions involved are unchanged.

1. Add a sell entry that takes 10 Metal and gives 2 Metal Ingots plus 1 point (`"Gives"` with the ingot blueprint, `"Price": 1`). Reload.
2. As a player who isn't an admin, with 10 Metal and a normal balance: `/sell <entry> 1` leaves 0 Metal, 2 more ingots and 1 more point.
3. **Rollback:** set the player's balance to 2,147,483,647 so the point credit is refused, give them 10 Metal again, and sell. **Fork:** the sale fails with a message to check inventory and points; the Metal is back and no ingots were added. (Official builds have no `Gives`; earlier builds of the feature kept the Metal.)
4. A sell entry with a `"Commands"` reward and no `"ExpectedOutput"` is refused before any items are removed.

More detail: [ArkShop/TESTING.md](../../ArkShop/TESTING.md).

## Testing

In chat and from the shop UI as a player who isn't an admin: items given; commands run and admin rights removed afterwards. Rollback: ten simulated checks of the sale, credit and command paths, plus a live sale with a refused credit, which restored the inventory and showed the failure message. Details: [ArkShop/TESTING.md](../../ArkShop/TESTING.md).
