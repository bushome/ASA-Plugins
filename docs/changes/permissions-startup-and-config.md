# Permissions: startup, config and the worker thread

**Plugin:** Permissions · **Category:** bug fixes · **Since:** 1.21, config rule changed after 1.21

## Problems

- A missing or broken `config.json` threw out of the DLL's load routine.
- The worker thread pool was a global, so its threads were created while the DLL was still loading. Anything that destroyed it under the Windows loader lock (a failed load, an unload) waited forever: the server hung at boot.

## Change

- After 1.21, startup runs from `Plugin_Init` and needs a readable, valid `config.json`. If it can't be read, the reason is logged and Permissions doesn't load; the server keeps running. (In 1.21 Permissions ran on default settings instead.) This is deliberate: on defaults, Permissions would open a fresh local SQLite database, so players on that map would lose their groups and any group changes would be written where the rest of the cluster never sees them.
- `Permissions.Reload` keeps the current settings if the file is bad.
- The thread pool is created at the end of startup.

## Testing

1.21: boot with `config.json` renamed, then restored and reloaded: the server boots and reload works afterwards. The stricter rule after 1.21 still needs a boot test with a missing and a broken `config.json`. See [TESTING.md](../../TESTING.md#permissions).
