# ASA-Plugins

ArkShop and Permissions for **ARK: Survival Ascended**, maintained in this repository.

This is an independently maintained fork of [ArkServerApi/ASA-Plugins](https://github.com/ArkServerApi/ASA-Plugins). It is not affiliated with the ArkServerApi team, and the changes in it are maintained here, separately from the upstream project. The plugins are built against the [AsaApi fork](https://github.com/bushome/AsaApi), whose releases include this Permissions build. The repository also carries the AdminPermissions and BabyStasisFix plugins from upstream.

| Plugin | Release | What's new in this release |
|---|---|---|
| ArkShop | [2.0](https://github.com/bushome/ASA-Plugins/releases/tag/ArkShop-v2.0) | Stacked timed-point overflow checks; kit-capacity check before payment |
| Permissions | [2.0](https://github.com/bushome/ASA-Plugins/releases/tag/Permissions-v2.0) | RAII ownership, first-login and reload fixes, MariaDB outage recovery and notices, SQLite durability |

**ArkShop 2.0 and Permissions 2.0 are the next independent maintenance milestone.** The existing 2.0 release pages were created by renaming the earlier release entries; the matching 2.0 source, rebuilt packages and version-specific smoke checks must be aligned before distribution. See the [consolidated 2.0 changelog](docs/changes/asa-plugins-2.0.md) and [testing records](TESTING.md).

## Changes

Each change has its own page in [docs/changes](docs/changes/README.md) with the problem, the change and the test results.

### ArkShop

**Bug fixes**

- Amounts that overflowed in `/buy`, `/buykit` and `/sell` are refused; new `MaxAmountPerCommand` limit (default 1000). [Details](docs/changes/arkshop-amount-limits.md)
- A failed reload keeps the old config; startup failures no longer crash the server or leave commands and hooks behind; export ordinals pinned to the official release. [Details](docs/changes/arkshop-config-and-startup.md)
- Points only taken when the balance covers them, bound MySQL parameters, unreadable kit data never saved, trades in one transaction, balances kept in range; MariaDB Connector/C 3.4.11 and SQLite 3.54.1. [Details](docs/changes/arkshop-database-and-trades.md)

- Stacked timed point rewards are checked for overflow; a kit purchase is refused before charging points if the kit-use total would exceed capacity. [Details](docs/changes/arkshop-timed-rewards-and-kit-capacity.md)

**Additions**

- Explorer notes from items and kits, for players who aren't admins (single notes and sets, a few per second). [Details](docs/changes/arkshop-explorer-notes.md)
- Sell entries that give items (`Gives`) or run commands (`Commands`), rolled back if they can't complete. [Details](docs/changes/arkshop-sell-rewards.md)
- Kits that would give nothing are refused before payment; `GachaResources` skips bad entries and takes a list that fills the Gacha's slots in the order written. [Details](docs/changes/arkshop-kits-and-gacha.md)

### Permissions

**Bug fixes**

- `Permissions.RemoveGroup` no longer crashes the server on SQLite. [Details](docs/changes/permissions-removegroup-crash.md)
- A failed sync keeps everyone's groups and is retried; syncs don't stall permission checks. [Details](docs/changes/permissions-sync.md)
- SQL escaping, safe group names, permission callbacks and `/groups` fixed. [Details](docs/changes/permissions-safety.md)
- No hang at boot from the worker thread; a bad config is reported instead of thrown. [Details](docs/changes/permissions-startup-and-config.md)
- Admins no longer lose their other groups on their first login on a map. [Details](docs/changes/permissions-ownership-and-login.md)
- MariaDB outages at startup or during operation are recoverable without restarting the game server. Cached permissions are kept; administrators receive outage notices and writes are refused with a reason while synchronization is unavailable. Recovery requires all three permissions tables to synchronize successfully. [Details](docs/changes/permissions-database-recovery.md)

**Behaviour and performance**

- Extending an active timed group adds only the requested time; admin auto-add notifies subscribed plugins; SQLite defaults to `synchronous=FULL`, with optional `SqliteFastCommits` for faster WAL commits. [Details](docs/changes/permissions-timed-groups-and-admins.md)
- Database resources, hooks, commands and synchronization threads use RAII ownership; first logins queue database registration, players from other maps retain their groups, and `Permissions.Reload` applies `ClusterSyncTime`. [Details](docs/changes/permissions-ownership-and-login.md)

### Both plugins

- SQLite 3.54.1, MariaDB Connector/C 3.4.11, SQLiteCpp 3.4.0, nlohmann/json 3.12.0; Visual Studio 2026 (v145). [Details](docs/changes/libraries-and-build.md)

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

Release packages are distributed through this repository's [Releases](https://github.com/bushome/ASA-Plugins/releases) page. For a manual release, run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Build\Stage-Releases.ps1` from the repository root after building both plugins. It checks the manifest and DLL file versions, copies the shipped configurations alongside the DLLs, and verifies the ZIP contents under the ignored `ReleaseStaging/<version>` folder.

## AI assistance

The code reviews and the changes in this fork were done with the help of AI models: Claude Opus 5.5 and GPT 6.2 Sol. Every change is tested privately on a separate test server first, then runs on the maintainer's live production cluster, where it gets further review under real player load before and after release. The results and the steps to check them yourself are in [docs/changes](docs/changes/README.md) and [TESTING.md](TESTING.md).

The coding conventions and the review and testing process are documented in [bushome/standards](https://github.com/bushome/standards).

## Credits

ArkShop and Permissions are published upstream by the `ArkServerApi` organization (originally Game Servers Hub). This fork builds on their work.

## License

MIT. See [LICENSE](LICENSE).
