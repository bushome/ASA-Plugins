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

## Testing

In chat and from the shop UI as a player who isn't an admin: items given; commands run and admin rights removed afterwards. Rollback: ten simulated checks of the sale, credit and command paths, plus a live sale with a refused credit, which restored the inventory and showed the failure message. Details: [ArkShop/TESTING.md](../../ArkShop/TESTING.md).
