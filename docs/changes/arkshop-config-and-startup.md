# ArkShop: config reload, startup and unload

**Plugin:** ArkShop · **Category:** bug fixes · **Since:** 1.82, startup rework after 1.82

## Problems

- **Failed reload:** `ArkShop.Reload` parsed the file straight into the live config. On a JSON syntax error everything after the error was lost, including `Messages`, and every command that sends a chat reply stopped answering until a good reload.
- **Boot crash:** a missing or broken `config.json`, or an unreachable database, made the plugin fail while loading after it had already registered its messaging manager with the API. The server then crashed at `InitGame`.
- **Partial startup:** if anything failed part-way through startup, the commands, hooks and timers registered before the failure stayed registered, pointing into a plugin that wasn't running.

## Change

- The file is parsed into a separate object and swapped in only if it parsed; on a failed reload the old settings stay. Looking up a message no longer throws when `Messages` or an entry is missing.
- Startup runs from `Plugin_Init`, not from the DLL's load routine. Every command, hook and timer is registered through one list, so a failure part-way removes everything added before it. The messaging manager is registered last. If startup fails, the reason is logged and the plugin doesn't load; the server keeps running. This is deliberate: running on defaults would open a fresh local database, so balances would read as 0 and purchases and rewards would be written where the rest of the cluster never sees them.
- `Plugin_Unload` removes everything through the same list. If a hook can't be removed, unload reports it instead of leaving the plugin half-removed.
- Exported functions return safely while the plugin isn't active.
- Export ordinals are pinned in `ArkShop.def` to the order of the official ArkShop release (1–18), with `RefundPoints` at 19 and `Plugin_Init` at 20, so plugins that import ArkShop's functions keep finding them.

## How to verify it yourself

Run on a test server, never live, with a copy of your database or a fresh one. Our runs used ASA game builds 97.21 to 101.26 with AsaApi 2.11 (this fork's builds); the steps hold on any build where the functions involved are unchanged.

| Case | Official 1.81 | This fork |
|---|---|---|
| Add a syntax error to `ArkShop/config.json` (delete a comma), run `ArkShop.Reload`, then use a chat command such as `/points` | The reload fails and chat commands stop replying | The reload reports the error, and commands keep replying with the old settings |
| Rename `config.json`, start the server | Crashes at `InitGame` | The server starts; ArkShop logs the error and doesn't load |
| Point the MySQL settings at a database server that isn't running, start | Crashes at `InitGame` | The server starts; ArkShop logs the error and doesn't load |
| `dumpbin /exports ArkShop.dll` | 1–18 in this order | The same 1–18, then `RefundPoints` 19 and `Plugin_Init` 20 |

Restore your config afterwards.

## Testing

- Reload with a syntax error, then a chat command: the official 1.81 build stopped replying; this build replies normally with the old settings kept.
- On the 1.82 build, a missing `config.json` or unreachable database at boot no longer crashed the server (the official 1.81 build crashed at `InitGame`).
- The startup rework: load, normal use, `ArkShop.Reload` and the shop UI with the pinned ordinals passed on the test server. The failure paths of the reworked startup (missing config, unreachable database) still need a retest.

See [TESTING.md](../../TESTING.md#arkshop).
