# Permissions: `RemoveGroup` crash on SQLite

**Plugin:** Permissions · **Category:** bug fix · **Since:** 1.21

## Problem

On SQLite, the default backend, `GetGroupMembers` held the players lock and then called `IsPlayerInGroup`, which locked it again. MSVC's `std::mutex` throws on the second lock, and the exception crashed the server. `Permissions.RemoveGroup` goes through that path, so any admin could crash the server with `Permissions.AddGroup ZTest` followed by `Permissions.RemoveGroup ZTest`. Any plugin calling the exported `GetGroupMembers` hit it too.

## Change

The member list is built without taking the lock a second time.

## How to verify it yourself

Run on a test server, never live, with a copy of your database or a fresh one. Our runs used ASA game builds 97.21 to 101.26 with AsaApi 2.11 (this fork's builds); the steps hold on any build where the functions involved are unchanged.

On SQLite (the default):

1. Over RCON: `Permissions.AddGroup ZTest`, then `Permissions.RemoveGroup ZTest`.
2. **Official:** the server crashes (unhandled C++ exception). **Fork:** the group is removed.

## Testing

Official build: `Permissions.AddGroup ZTest`, then `Permissions.RemoveGroup ZTest` over RCON crashed the server (unhandled C++ exception). This build: the group is removed. See [TESTING.md](../../TESTING.md#permissions).
