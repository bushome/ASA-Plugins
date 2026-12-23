# ArkShop: points, kit data and trades in the database

**Plugin:** ArkShop · **Category:** bug fixes · **Since:** 1.82, trade and total-spent changes after 1.82

## Problems

- Points were read, checked and written in separate steps, so two purchases at the same time could both pass the balance check.
- MySQL values were pasted into the query text instead of being bound.
- Kit data that couldn't be read was saved back as empty, which reset a player's kit uses.
- A point trade took the points from the sender and credited the receiver in separate statements, so a failure between them lost points.
- A credit could push a balance, or the `TotalSpent` total, past the `int` range.

## Change

- Points are only taken when the balance covers them, in one statement. A failed delivery refunds what was taken.
- MySQL values are bound parameters.
- Kit data that couldn't be read is never saved; the player gets "Your kit data couldn't be read" and the row stays unchanged.
- A trade runs as one database transaction: both sides change or neither does. If the trade can't be confirmed, the player gets the new `TradeFailed` message. On MySQL and MariaDB the players table must use a transactional storage engine (InnoDB, for example); otherwise trades are refused with an error in the log.
- Credits that would pass 2,147,483,647 are refused, and `TotalSpent` stays in the `int` range on both backends.
- The log says at startup which database is in use: the MySQL/MariaDB host, database and table, or the SQLite file. The password is never logged. Before, a shop left on SQLite because `UseMysql` was off looked the same as one connected to MariaDB.
- A failed connection is logged with the server's reason, such as a wrong password or no access to the database.
- ArkShop doesn't start on a players table made by ArkShop for ASE, and says why. Before, it started and every player lookup failed. Both games use the table name `ArkShopPlayers` but different player IDs, so each needs its own database or another `MysqlPlayersTable`.
- MariaDB Connector/C 3.4.11, with the `MysqlSSL` and `MysqlSSLVerify` settings, and SQLite 3.54.1.

## How to verify it yourself

Run on a test server, never live, with a copy of your database or a fresh one. Our runs used ASA game builds 97.21 to 101.26 with AsaApi 2.11 (this fork's builds); the steps hold on any build where the functions involved are unchanged.

1. **Unreadable kit data:** set a player's `Kits` value in the database to `{bad`, then `/buykit <kit>` or `/kit <kit>` as that player. **Official:** the kit data is replaced with defaults (used kits come back). **Fork:** "Your kit data couldn't be read", no points taken, and the row is unchanged.
2. **Spending:** with a balance of exactly a kit's price, `/buykit` works once and the next attempt is refused with no change.
3. **Escaping (MySQL):** a kit named `Bob's` can be bought and redeemed.
4. **Trades:** `/trade <player> <amount>` moves the points; a trade larger than the balance changes nothing. On MySQL or MariaDB, `ALTER TABLE ArkShopPlayers ENGINE=MyISAM` (on a test database), then trade: refused, with an error in the log about the storage engine; change it back to `InnoDB` afterwards.
5. **Balance limit:** set a player to 2,147,483,647 points and give them more (for example a timed reward): the credit is refused and the balance stays put.

The atomic spend and parameter binding were also tested with a stand-alone harness of the database layer against MariaDB and SQLite. That harness will be added to the repository and linked here.

## Testing

The database layer was compiled outside the game and run against MariaDB 10.11 with Connector/C 3.4.11 under three `sql_mode` settings: an id with `'` and `\` round-trips, an injection string matches nothing, the conditional spend allows the exact balance and refuses overspending, a 128 KB kit JSON and UTF-8 names round-trip, a missing table fails cleanly, and TLS settings work with and without TLS on the server. In game: buying, selling, kits, trades and the unreadable-kit case. See [TESTING.md](../../TESTING.md#arkshop).

The startup messages were checked on 23 December 2026 with the plugin's database code compiled on Linux against MariaDB 10.11: an empty and an existing database, a missing database, a user without the right to create tables, a wrong password, no server, an empty database name, and a table made by the other game's ArkShop. Not run in game yet.
