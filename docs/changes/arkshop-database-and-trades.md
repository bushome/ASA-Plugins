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
- MariaDB Connector/C 3.4.11, with the `MysqlSSL` and `MysqlSSLVerify` settings, and SQLite 3.54.1.

## Testing

The database layer was compiled outside the game and run against MariaDB 10.11 with Connector/C 3.4.11 under three `sql_mode` settings: an id with `'` and `\` round-trips, an injection string matches nothing, the conditional spend allows the exact balance and refuses overspending, a 128 KB kit JSON and UTF-8 names round-trip, a missing table fails cleanly, and TLS settings work with and without TLS on the server. In game: buying, selling, kits, trades and the unreadable-kit case. See [TESTING.md](../../TESTING.md#arkshop).
