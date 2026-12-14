# Bundled libraries and build

**Plugins:** ArkShop, Permissions · **Category:** dependencies and build

- **SQLite 3.54.1** (both plugins), from the official amalgamation. Permissions bundled SQLite 3.21.0 (2017) with a mismatched 3.20.1 header. Existing databases open unchanged.
- **MariaDB Connector/C 3.4.11** (both plugins), with zlib, Windows x64 with Schannel TLS. Permissions' MySQL wrapper had been compiled against MySQL 5.7 headers while linking Connector/C, so prepared statements would have corrupted memory; headers and library now match. MySQL 8 and MariaDB 11.4 and later need TLS enabled on the server; see `Permissions/Configs/notes.txt`.
- **SQLiteCpp 3.4.0** (Permissions).
- **nlohmann/json 3.12.0** (both plugins).
- **Build:** Visual Studio 2026 (v145 toolset); build warnings cleared. Releases are built by GitHub Actions for `ArkShop-v*` and `Permissions-v*` tags.

License notices for everything compiled in are in each plugin's `THIRD-PARTY-NOTICES.md`.

## How to verify it yourself

1. Open an existing ArkShop or Permissions SQLite database with the new builds: it loads unchanged.
2. On MySQL 8 or MariaDB 11.4 and later, both plugins connect over TLS; see `Permissions/Configs/notes.txt` for older MariaDB.
3. The versions bundled are listed in each plugin's `THIRD-PARTY-NOTICES.md`.

## Testing

The full plugin set was rebuilt and run with these libraries, including third-party plugins built against older headers; shop purchases, sales, kit redemption and a web store order worked. See [TESTING.md](../../TESTING.md).
