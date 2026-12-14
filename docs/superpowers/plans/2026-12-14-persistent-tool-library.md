# Persistent tool library Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Reuse verified, pinned native tools across authoring sessions.

**Architecture:** Store SHA-256 source objects plus a checksummed, atomically replaced catalog. The driver provides native verification and session-only sealed execution to a library dispatcher; the store never executes files.

**Tech Stack:** C99, Linux/glibc, QBE, existing JSON and SHA-256 helpers, Make.

**Spec:** [Approved library design](../specs/2026-12-14-persistent-tool-library-design.md)

## Global Constraints

- Permitted: local implementation, builds, native and sanitizer suites, package and extracted smoke. No remote publication or live installation. One writer and task-owner review on the feature branch.
- Evidence: real stdio calls, readback after restart, recorded exit statuses. No new dependencies or grants. Keep default 13 tools and manifest serving unchanged. Limit all persistent access to a configured private 0700 directory.
- This checklist is the task tracker. Run from the repository root.

## Review Focus

- A missing catalog with remaining objects must not silently create a new library.
- An old mutation retried after rollback must not overwrite the current revision.
- A corrupt source must not run even on a warm cache hit.
- Escaped metadata and compatibility text must fit the complete response frame.
- A cached tool must not consume a caller's last compiled handle or inherit permissions.

---

### Task 1: Atomic local snapshots

**Files:** `compiler/apx_library.c`, `compiler/apx_library.h`, `tests/test_library_store.c`, `Makefile`.

**Interfaces:** `int apx_library_open(const char *path)` returns a pinned directory fd or -1; `const char *apx_library_load(int fd, ApxLibrary *out, int exclusive)` holds a lock until `apx_library_end(int fd, ApxLibrary *lib)`. `apx_library_publish` writes an immutable source and one catalog record under the exclusive lock.

- [x] Exercise storage through the native test binary: `assert(fd >= 0)` for private roots; reject missing catalogs, unsafe files, corrupt objects and oversized publication. Interrupt at the catalog replacement boundary.
- [x] Run `make test-library-store` before implementation; expect absent storage API. Implement bounded descriptor-relative I/O, exact readback, file/directory sync and cooperative locking.
- [x] Run `make test-library-store` to a clean exit and commit the storage contract.

### Task 2: Agent lifecycle

**Files:** `compiler/apx_driver.c`, `compiler/apx_library_mcp.c`, `compiler/apx_library.h`, `compiler/apx_serve.c`, `compiler/apx_serve.h`, `tests/test_library_fsync.c`, `resources/schemas/mcp-agent-catalog.v1.json`, `tests/test_library.c`, `Makefile`.

**Interfaces:** consume Task 1. Driver passes verification and invocation callbacks to `apx_library_call`; expose the seven `apodexis_` operations in the spec through both startup forms, activated only by `--library`.

- [x] Add `make test-library` exercising real stdio: `assert(tool_count == 20)` only in enabled mode. Witness missing discovery first.
- [x] Wire closed schemas, strict argument/ID admission, verified save, version-pinned reads, bounded paging, source/contract diff, immutable update and rollback, replay and same-version races. Test wrong contracts, missing tests, stale cursors, lost replies, escaped metadata and replay after rollback.
- [x] Compile on cold admission; require exact language and regenerated identities, successful tests, no grants. Assert distinct version outputs, corruption rejection on cache hits, recovery after fuel exhaustion and unchanged caller handles.
- [x] Checkpoint: run `make check test-library` and review the driver/storage join before committing.

### Task 3: Distribution and regression evidence

**Files:** `Makefile`, `docs/tool-library.md`, `docs/binary-distribution.md`, `README.md`, `CHANGELOG.md`.

**Interfaces:** consume Task 2 via the extracted `bin/apx-mcp` and `bin/apodexis mcp` with the shipped catalog.

- [x] Confirm a baseline package lacks the library guide. Include the guide, examples, limits and security boundaries; bind the native test client to the sanitizer build and to the relocated executables.
- [x] Run `make all check test`, `make test-sanitize`, `make dist` and `make test-library-dist`. Expect all exits zero and real configuration-validator restart, search, edit, diff, invocation and rollback checks.
- [x] Review the full diff and commit the delivery changes. Verify the merge tree before landing on local main only.
