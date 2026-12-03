# ASA ArkShop sell-reward testing

## ASA and ASE records

[ASA TESTING.md](https://github.com/bushome/ASA-Plugins/blob/master/TESTING.md#L43) records successful item and command rewards through chat and ArkShopUI as a non-admin player. [ASE TESTING.md](https://github.com/bushome/ASE-Plugins/blob/master/TESTING.md#L38) also covers successful item and command rewards, insufficient items, and invalid reward configuration. The later [ASE PR #3 review](https://github.com/ArkServerApi/ASE-Plugins/pull/3#discussion_r4770540855) covers recovery after a sale has begun, with a separate [live failed-payout case](https://github.com/ArkServerApi/ASE-Plugins/pull/3#discussion_r4771030653).

## Live ASA baseline before the port

The test player started with 10 Metal, 5 Metal Ingots, and 2,147,483,647 points. The user ran one sale configured to exchange 10 Metal for 2 Ingots and 1 point. The player ended with 0 Metal, 5 Ingots, and the same point balance. The sale had removed the metal before the failed payout and did not recover it.

## ASA port verification

The Windows Release x64 build succeeded. Ten checks passed with the ASA sale, point-credit, and command-runner code and simulated game inventory, database, and console calls.

| Check | Result |
| --- | --- |
| Mixed sale and item-only sale | Removed the verified quantity, delivered the full reward, and reported success |
| Second stack could not be removed | Restored the first stack and withheld the payout |
| Partial item delivery | Removed the partial reward and recovered the sold stacks |
| Rejected point credit, including an existing reward stack and a partly sold stack | Restored the sold quantity and removed only the added reward quantities |
| Wrong command output or command exception | Recovered the inventory, withheld the points, and cleared temporary admin access |
| Command has no `ExpectedOutput` | Refused the entry before removing items |
| Credit succeeded but the points notification failed | The sale still completed |

The patched SQLite credit statement was also tested with an in-memory database. It accepts a credit that reaches 2,147,483,647 and rejects a credit above that value or for a missing player. MariaDB uses the same bound in its prepared statement.

## Live ASA retest after the port

The patched DLL was tested with the same `test_sale_rollback` entry. After `/sell test_sale_rollback 1`, the player reported 10 Metal and 5 Ingots. Chat showed that the sale could not be completed and told the player to check inventory and points before retrying. The live inventory rollback and failure message passed.

The ending point balance and shop log were unreported. The expected balance is 2,147,483,647. The expected log entries are `Items recovered: true` and `Reward items removed: true`.

The normal-balance control is pending on the patched DLL. It should leave the player with 0 Metal, 7 Ingots, and 1 additional point.

## Command reward configuration

Each command in a `SellItems` entry must set `ExpectedOutput` to the exact console response that confirms the reward. The older bundled `DefeatBoss` sale example was removed because the test record confirms the boss award but does not record a console response that verifies delivery. Existing command sale entries need a verified response before they can be used with this build. The `ExpectedOutput` check is specific to sales.

ArkShop can restore inventory and withhold points after a failure. Game effects already applied by a console command may persist, including when a later reward or payout fails. Use commands that tolerate another attempt if their effects can outlive the sale.
