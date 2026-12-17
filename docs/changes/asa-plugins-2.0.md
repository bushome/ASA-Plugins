# ArkShop 2.0 and Permissions 2.0 — independent maintenance baseline

**Status:** published on 17 December 2026. [ArkShop 2.0](https://github.com/bushome/ASA-Plugins/releases/tag/ArkShop-v2.0) and [Permissions 2.0](https://github.com/bushome/ASA-Plugins/releases/tag/Permissions-v2.0) are available as rebuilt, version-stamped packages. The local release ZIPs match the SHA-256 digests of the uploaded assets; their DLLs and manifests were verified as version 2.0. The [matching build source](https://github.com/bushome/ASA-Plugins/tree/78a8f0a8bf2c83efafc4ed049ab3ab977979ba64) is on master. The existing 2.0 tags predate that version-specific source preparation and have not been moved.

The 2.0 designation consolidates the cumulative modernization of the independently maintained ASA plugins. It is a maintenance milestone, not a claim that every listed change was introduced after 1.83 or 1.22.0, or that a breaking public API change has been made. The runtime source for those two plugins is unchanged from the preceding release baseline; the 2.0 preparation updates version and release metadata, documentation and packaging checks. AdminsPermissions and BabyStasisFix are not part of this release.

## ArkShop 2.0 — point and transaction safety, modernization, features

### Reliability and safety

- Validate purchase, kit and sale amounts and checked price/quantity arithmetic; reject out-of-range stacked timed point rewards and credits. `General.MaxAmountPerCommand` defaults to 1000.
- Debit points conditionally against the available balance; keep balances and `TotalSpent` in range; refund failed deliveries. Point trades are transactional and require a transactional storage engine on MariaDB/MySQL, rather than losing one side of a failed trade.
- Bind database values as parameters and avoid overwriting unreadable kit data. Refuse empty kits and purchases that exceed kit-use capacity before charging.
- Validate config reloads without replacing the working config on failure, and handle startup/unload failures with controlled plugin lifecycle and cleanup.
- Verify sale removals and rewards, restoring sold stacks and reversing partial item rewards if delivery or point credit fails. Command-based sale rewards must specify `ExpectedOutput`; arbitrary side effects already applied by a console command cannot necessarily be undone.

Details: [amount limits](arkshop-amount-limits.md), [config and startup](arkshop-config-and-startup.md), [database and trades](arkshop-database-and-trades.md), [timed rewards and kits](arkshop-timed-rewards-and-kit-capacity.md), [sale rewards and rollback](arkshop-sell-rewards.md).

### Features and compatibility

- Item and command sale rewards in addition to ordinary point sales.
- Explorer notes from shop items and kits for non-admin players, including note sets.
- Ordered `GachaResources` lists with validation; the older object form remains supported.
- The official export ordinals are pinned to preserve the existing shop UI entry points. The [open-source ArkShopUI](https://github.com/bushome/ArkShopUI) is used in the recorded shop-window tests. Neither DLL version numbers nor this changelog by themselves guarantee compatibility with every closed-source UI or third-party plugin.

Details: [explorer notes](arkshop-explorer-notes.md), [kits and Gacha](arkshop-kits-and-gacha.md), [export compatibility](arkshop-config-and-startup.md).

## Permissions 2.0 — ownership, database reliability, cluster synchronization

- RAII ownership of database resources, hooks, commands, locks and synchronization thread, with startup rollback and orderly teardown.
- One synchronization thread replaces the prior thread pool. First-login registration and database reads for new players move off the game thread; existing group membership is preserved when players or administrators first join another map.
- `Permissions.Reload` applies `ClusterSyncTime`. Fix timed group extensions and notify subscribed plugins when an administrator is automatically added to their group.
- Automatic MariaDB recovery after startup or runtime outages. Failed reads keep the last successful permissions snapshot (or an empty one if no sync has succeeded). Recovery requires the group, player and tribe tables to synchronize successfully and the snapshot to be applied.
- In-game administrator outage notices, database status in `/groups`, and descriptive refusal of writes while the database is unavailable. Missing or invalid config remains distinct from a temporary database outage.
- SQLite `Permissions.RemoveGroup` crash fix, SQL escaping and group name validation, improved callback safety, and SQLite `synchronous=FULL` by default. Optional `SqliteFastCommits` allows faster WAL commits with a durability trade-off.

Details: [resource ownership and first logins](permissions-ownership-and-login.md), [sync](permissions-sync.md), [database recovery](permissions-database-recovery.md), [timed groups and SQLite](permissions-timed-groups-and-admins.md), [startup/config](permissions-startup-and-config.md), [SQLite group removal](permissions-removegroup-crash.md), [permissions safety](permissions-safety.md).

## Shared build baseline and upgrade notes

- Prior releases incorporated SQLite 3.54.1 and MariaDB Connector/C 3.4.11; Permissions also incorporates SQLiteCpp 3.4.0. Both use nlohmann/json 3.12.0 and Visual Studio 2026 (v145). See [bundled libraries and build](libraries-and-build.md).
- Existing ArkShop and Permissions databases, server configuration files and command interfaces are retained from 1.83/1.22.0. No additional database migration or config rewrite is introduced by the 2.0 version increment. Back up the databases and retain your existing `config.json`; inspect the included sample config for opt-in settings.
- The source manifests retain their previous minimum API fields. Prior verification used [AsaApi 2.11](https://github.com/bushome/AsaApi); compatibility of every older API release and third-party binary has not been independently established.
- DLL file metadata is generated from `PluginInfo.json` during the build: product version 2.0, file version 2.0.0.0, product identifies ASA. The CI release workflow preserves the exact numeric version spelling and refuses mismatching DLL metadata. The manual packaging script verifies the DLL and manifest content inside each ZIP.

## Verification and release checklist

The cumulative code changes were exercised in the existing [TESTING.md](../../TESTING.md) and individual change pages. Tests include ASA purchases, sales, failure recovery, timed points and kit capacity; Permissions group operations, first-login preservation, reload, database outage recovery and notices, and final SQLite startup/write smoke testing. The earlier tests did not include every cross-map trade or a separate restart after the final new SQLite group was created.

Version-specific release checks:

1. **Completed:** built Permissions (Ark / x64) and ArkShop (Release / x64) with their 2.0 manifests.
2. **Completed:** both DLLs report file version 2.0.0.0 and product version 2.0. Verified identical DLL and manifest bytes in the local archives and matched both uploaded ZIP SHA-256 digests.
3. **Runtime smoke check:** boot the test server with both new DLLs and their 2.0 manifests, retaining the existing configuration and database. Confirm the loader logs version 2 for both, dependent plugins load, and normal group lookup, point balance, shop purchase, sale and kit redemption work. This is a smoke check of the new binaries, not a claim that every historical test was rerun.
4. **Published:** both verified ZIPs are attached to their release pages. The existing `Permissions-v2.0` and `ArkShop-v2.0` tags still precede the matching version-specific source commit; the direct build-source link above identifies it until the maintainer aligns the tags. Retain the preceding 1.x tags.

