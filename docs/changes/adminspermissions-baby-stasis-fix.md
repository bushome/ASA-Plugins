# AdminsPermissions 1.2 and BabyStasisFix 1.11

**Status:** release candidates, 17 December 2026. Full builds and ASA test-server verification are pending.

Both manifests now declare AsaApi 2.11, the SDK used for these changes. Compatibility with older API binaries has not been verified; this is a conservative release minimum, not a claim that every older API is incompatible. The current shared version-resource build files derive the DLL version from each manifest.

## AdminsPermissions

- Parse and validate the existing configuration into immutable typed settings at startup. Audit messages use the same formatting implementation for validation and dispatch. No new configuration fields are required.
- Check the game thread and whether Permissions is loaded before authorizing a delegated command. The dependency check is performed when a command is used, rather than during startup: the ASA loader does not guarantee dependency order. Permissions still determines whether the player has the specific `Cheat.<command>` permission.
- The non-copyable privilege guard snapshots both original flags before elevation, and restores both independently, including when the second flag assignment or command execution throws.
- The gameplay audit is written before dispatch. Optional Discord delivery uses the existing webhook configuration, suppresses mentions in the payload, and reports queue or delivery failure without exposing the webhook URL or response body. A webhook failure does not cancel an authorized command.
- The Windows command-line argument allocation used for map naming is now scoped.

### ASA test-server checklist

1. Build **Release / x64** against the current AsaApi and Permissions libraries. Verify the DLL file version is 1.2.0.0 and the manifest version is 1.2.
2. Use a test group with permission for one harmless delegated command. Confirm a non-admin in the group can use that command; an ungranted command and the same delegated command after revocation are denied. Confirm neither admin nor cheat privileges are retained after dispatch.
3. Confirm gameplay audit logging and the existing `PrintToChat` option. With a test Discord webhook enabled, confirm one audit message, with user-supplied mention-like text not triggering a mention.
4. Use an invalid/unavailable test webhook endpoint. An authorized command should still run, the gameplay audit should remain, and the webhook failure should be logged without the URL. Confirm an invalid configuration is rejected at startup without registering the command.
5. On an isolated test server only, verify the missing/inactive Permissions path refuses delegated commands (if the DLL loader permits the plugin to load). Do not remove the dependency from a live server. Verify unload/reload leaves no duplicate chat callback.

## BabyStasisFix

- Retains the existing selection of owned, living, stasised baby dinosaurs and the configured scan interval (default 600 seconds). Enumeration and engine calls remain on the game thread.
- Each scan reports dinosaur actors enumerated, babies unstatised, total scan duration and enumeration duration in milliseconds. This provides evidence for deciding whether a bounded, multi-tick scan is needed; no unmeasured scheduling rewrite was made.
- One non-copyable runtime owns the BeginPlay hook and recurring timer. Partial initialization rolls back the hook, the timer is started only once, and normal unload cancels the timer before removing the hook. The current AsaApi provides module-level artifact cleanup as a fallback.
- Bundled nlohmann/json updated from 3.11.3 to the same 3.12.0 header used by ArkShop and the API.

### ASA test-server checklist

1. Build **Release / x64**. Verify DLL file version 1.11.0.0 and the manifest version 1.11.
2. On a separate test map with an owned baby, allow it to enter stasis. Wait for the configured interval (use a shorter valid interval on the test server if needed). Check the scan count and confirm the baby is woken and maturation progresses as intended.
3. Compare the logged scan and enumeration duration on a lightly populated and a busy map. Confirm that the scan does not cause a noticeable hitch; record the observed durations before considering a multi-tick implementation.
4. Confirm one scan per interval following startup and a plugin reload; verify no scans continue after unload. Restore the production interval after testing.
5. Confirm zero, negative, fractional and oversized `tick` settings are rejected cleanly. Restart with the valid configuration. Verify maturation progress across a normal save/restart in the original intended scenario.

## Pre-build verification

- Both changed translation units passed targeted MSVC v145 syntax-only checks against the current ASA SDK.
- A native harness using the actual extracted configuration and payload logic passed 22 checks: valid and invalid AdminsPermissions settings, optional webhook defaults, audit-format validation, tick boundaries (including unsigned overflow), and empty Discord mention parsing.
- A separate native mock-host harness using the actual privilege guard and runtime classes passed nine checks: elevation and original flag restoration, injected partial-elevation and dispatch exceptions, hook failure, timer-start rollback, single timer registration, and reverse cleanup order.
- These are syntax and isolated logic tests, not linked plugin builds, actual engine execution, Discord delivery, or measured in-game performance. The test-server checklist remains open.
