# Standard Library Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Deliver usable collections and all ten Phase 3 categories for native Apodexis.

**Architecture:** Keep fixed-type operation definitions beside bounded C primitives, with one compiler and runtime dispatch join. Compile record selectors, typed CSV and predicates specially, not via a guest callback ABI. Keep privileged effects in the existing broker.

**Tech Stack:** C99, QBE, existing JSON/runtime, GNU Make, optional SQLite.

**Spec:** [Phase 3](../specs/2026-12-14-standard-library-design.md)

## Global Constraints

Local implementation and verification, including native tests, sanitizer checks, distribution and disposable Hermes exercises. No inference benchmarks, remote publishing, live data writes or extra mandatory runtime dependencies. One integration owner and reviewer. Isolated module producers have private staging areas only and no Git or profile writes. Shared files are owned by the integrator.

## Review Focus

- Compiler, editor and module linker must agree on predicate/name binding; legacy declarations must not be silently reinterpreted.
- Equal-key stability, negative/empty inputs, overflow, immutable aliases and duplicate keys need explicit tests.
- Refuse malformed text, byte encodings and over-budget data rather than silently truncating.
- All stream consumers must handle split boundaries and terminal fragments; never widen guest IO.
- Library snapshots and tool contracts must survive restart and packaging.

### Task 1: Native collection and table framework

**Files:** `compiler/apx_frontend.c`, `compiler/apx_qbe.c`, `compiler/apx_modules.c`, `compiler/apx_edit.c`, `runtime/apx_runtime.c`, `runtime/stdlib/`, `Makefile` and collection fixtures.

**Interfaces:** preserve `apx_builtin` / `apx_builtin3`, add a checked extension table and compiler-only argument roles.

- [x] Show an unsupported collection call with the previous binary, then exercise sorting, filtering, checked extrema, indexed/grouped records, fast map construction, aliasing and errors in native tests, including editor and import paths.
- [x] Run `make test-collections` with independent expected outputs before committing.

### Task 2: Table, calendar, text, math, byte and format primitives

**Files:** `runtime/stdlib/<group>.inc`, `runtime/stdlib/<group>.def`, `examples/stdlib/<group>.apx`, `docs/stdlib/<group>.md` per family. Distinct groups: csv, dates, text, math, binary, formats, archive, stream. Integrator owns the compiler typed CSV and all shared files.

**Interfaces:** `static ApxValue *std_GROUP(int,ApxValue*,ApxValue*,ApxValue*)`, deterministic `APX_OP` registry. Operator-free paths.

- [x] Integrate one bounded module per family. Verify examples, boundary and refusal cases and repeated native invocation. Confirm real serialization and external interoperability for encodings/archives.
- [x] Run `make test-stdlib` and verify every advertised family and catalog entry.

### Task 3: Broker and delivery

**Files:** `compiler/apx_host.c`, `compiler/apx_sqlite.inc`, runtime and frontend names, `Makefile`, docs, protocol catalog, package and integration tests.

**Interfaces:** operator-only SQLite profile, default-denied chunk and database effects, existing CLI/MCP plus additive resources.

- [x] Verify ordinary execution refuses both effects and explicitly authorized fixtures succeed. Verify a bounded incremental report across real chunks and operator-pinned SQLite operations.
- [x] Run clean `make all check test`, `make test-sanitize`, package and relocated `make test-library-dist`. Smoke actual Hermes and saved tools. Review and land on local main. Report blocked gates separately.
