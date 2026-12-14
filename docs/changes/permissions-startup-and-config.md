# Permissions: startup, config and the worker thread

**Plugin:** Permissions · **Category:** bug fixes · **Since:** 1.21, config rule changed after 1.21

## Problems

- A missing or broken `config.json` threw out of the DLL's load routine.
- The worker thread pool was a global, so its threads were created while the DLL was still loading. Anything that destroyed it under the Windows loader lock (a failed load, an unload) waited forever: the server hung at boot.

## Change

- After 1.21, startup runs from `Plugin_Init` and needs a readable, valid `config.json`. If it can't be read, the reason is logged and Permissions doesn't load; the server keeps running. (In 1.21 Permissions ran on default settings instead.) This is deliberate: on defaults, Permissions would open a fresh local SQLite database, so players on that map would lose their groups and any group changes would be written where the rest of the cluster never sees them.
- `Permissions.Reload` keeps the current settings if the file is bad.
- The thread pool is created at the end of startup.

## How to verify it yourself

Run on a test server.

1. Rename `Permissions/config.json` and start the server. **Fork:** the log says Permissions requires a readable, valid `config.json` and Permissions doesn't load (plugins that depend on it, such as ArkShop, don't load either). **1.21:** it started on defaults.
2. Restore the file and start: Permissions loads.
3. Add a syntax error and run `Permissions.Reload`: the reload is refused and the current settings stay.

## Testing

1.21: boot with `config.json` renamed, then restored and reloaded: the server boots and reload works afterwards. The stricter rule after 1.21 still needs a boot test with a missing and a broken `config.json`. See [TESTING.md](../../TESTING.md#permissions).
