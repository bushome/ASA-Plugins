# Permissions: `RemoveGroup` crash on SQLite

**Plugin:** Permissions · **Category:** bug fix · **Since:** 1.21

## Problem

On SQLite, the default backend, `GetGroupMembers` held the players lock and then called `IsPlayerInGroup`, which locked it again. MSVC's `std::mutex` throws on the second lock, and the exception crashed the server. `Permissions.RemoveGroup` goes through that path, so any admin could crash the server with `Permissions.AddGroup ZTest` followed by `Permissions.RemoveGroup ZTest`. Any plugin calling the exported `GetGroupMembers` hit it too.

## Change

The member list is built without taking the lock a second time.

## Testing

Official build: `Permissions.AddGroup ZTest`, then `Permissions.RemoveGroup ZTest` over RCON crashed the server (unhandled C++ exception). This build: the group is removed. See [TESTING.md](../../TESTING.md#permissions).
