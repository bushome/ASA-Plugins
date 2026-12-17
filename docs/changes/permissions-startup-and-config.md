# Permissions: startup, config and the worker thread

**Plugin:** Permissions · **Category:** bug fixes · **Since:** 1.21, config rule changed after 1.21

## Problems

- A missing or broken `config.json` threw out of the DLL's load routine.
- The worker thread pool was a global, so its threads were created while the DLL was still loading. Anything that destroyed it under the Windows loader lock (a failed load, an unload) waited forever: the server hung at boot.

## Change

- After 1.21, startup runs from `Plugin_Init` and needs a readable, valid `config.json`. If it can't be read, the reason is logged and Permissions stays loaded but inactive; the server keeps running. (In 1.21 Permissions ran on default settings instead.) This is deliberate: on defaults, Permissions would open a fresh local SQLite database, so players on that map would lose their groups and any group changes would be written where the rest of the cluster never sees them.
- `Permissions.Reload` keeps the current settings if the file is bad.
- The thread pool is replaced by a single sync thread, started at the end of startup and stopped on unload. See [first logins, resource ownership and reload](permissions-ownership-and-login.md).

## How to verify it yourself

Run on a test server.

1. Break `Permissions/config.json` (remove a comma, for example) and start the server. **Fork:** the log gives the parse error and says Permissions requires a readable, valid `config.json`. Permissions stays inactive, the server boots and accepts logins, and plugins that depend on it load and log that it's missing. Its commands aren't registered while it's inactive, so they get no reply; fix the file and restart. **1.21:** it started on defaults.
2. Restore the file and start: Permissions loads.
3. Add a syntax error and run `Permissions.Reload`: the reload is refused and the current settings stay.

## Testing

1.21: boot with `config.json` renamed, then restored and reloaded: the server boots and reload works afterwards. After 1.21, on 15 December 2026: boot with a missing comma in `config.json`; the error is logged, Permissions stays inactive, the server boots and dependent plugins load. See [TESTING.md](../../TESTING.md#permissions).
