# Ark Survival Ascended

This repository holds official and open-source plugins for ARK: Survival Ascended

Join the discord https://discord.gg/2uRNp99M9r

## About this fork

This is a maintained fork of [ArkServerApi/ASA-Plugins](https://github.com/ArkServerApi/ASA-Plugins) with fixes and additions for **ArkShop** and **Permissions** that are offered upstream but not merged yet. The plugins are built against the [AsaApi fork](https://github.com/bushome/AsaApi), whose releases include this Permissions build.

| Plugin | Version | Upstream pull requests |
|---|---|---|
| ArkShop | 1.82 | [#26](https://github.com/ArkServerApi/ASA-Plugins/pull/26) (fixes), [#27](https://github.com/ArkServerApi/ASA-Plugins/pull/27) (1.82 additions) |
| Permissions | 1.21 | [#25](https://github.com/ArkServerApi/ASA-Plugins/pull/25) (fixes), [#27](https://github.com/ArkServerApi/ASA-Plugins/pull/27) (1.21 follow-ups) |

### ArkShop
- **Fixes (#26):** points are only taken when the balance covers them, in one statement; MySQL values are bound parameters; no points taken for nothing; kit data that couldn't be read is never saved; amount overflow, failed reloads and load failures fixed; exceptions kept out of commands and hooks; clearer messages when a purchase or trade fails. MariaDB Connector/C 3.4.11 (`MysqlSSL` / `MysqlSSLVerify` settings) and SQLite 3.54.1.
- **1.82:** explorer notes that unlock for non-admin players (single notes and sets, a few per second); sell entries that give items (`Gives`) or run commands (`Commands`); kits that would give nothing are refused before payment; bad `GachaResources` entries are skipped instead of failing after payment; `GachaResources` also takes a list of `{ "Blueprint", "Quantity" }` entries that fill the Gacha's resource slots in the order written (the older object form fills them in alphabetical order of the blueprint paths).

### Permissions
- **Fixes (#25):** `RemoveGroup` crash, callback cache, sync failures, config load and MySQL safety; MariaDB Connector/C 3.4.11; SQLite 3.54.1.
- **1.21:** admin auto-add notifies subscribed plugins, cheaper SQLite commits (WAL with `synchronous=NORMAL`), extending a running timed group adds only the active hours; SQLiteCpp 3.3.3. Database notes are in `Permissions/Configs/notes.txt` (MySQL 8 / MariaDB 11.4+ need TLS enabled on the server).

Both plugins bundle nlohmann/json 3.12.0 and build with Visual Studio 2026 (v145 toolset).

### Testing

How this fork is tested: the test procedure, the game and API builds, every plugin on the test and live servers with its version, the results for each change, and what is not covered. See [TESTING.md](TESTING.md).

### Building

The projects find AsaApi by a relative path, so clone the [AsaApi fork](https://github.com/bushome/AsaApi) **next to** this repository, as a folder named `AsaApi`:

```
<any folder>\AsaApi          git clone https://github.com/bushome/AsaApi.git AsaApi
<any folder>\ASA-Plugins     this repository
```

1. Build `AsaApi\AsaApi.sln` once (**Release / x64**). The plugins include AsaApi's vcpkg packages (`AsaApi\AsaApi\vcpkg_installed\...`) and link `AsaApi\out_lib\AsaApi.lib`, which that build produces.
2. Build `Permissions\Permissions.sln` (**Ark / x64**) first: ArkShop links `Permissions\out_lib\Permissions.lib`.
3. Build `ArkShop\ArkShop.sln` (**Release / x64**).

Ready-made zips are on this fork's [Releases](https://github.com/bushome/ASA-Plugins/releases) page.
