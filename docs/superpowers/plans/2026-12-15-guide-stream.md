# Guide and streaming implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Restore compact semantics, improve discovery, and bound transient storage for streaming loops.

**Architecture:** Generate reference material and search metadata together. Retain the C99/QBE runtime and add compiler-controlled iteration lifetimes only where safe.

**Tech Stack:** C99, QBE, existing Python maintenance and integration tooling.

**Spec:** [Guide and stream design](../specs/2026-12-15-guide-stream-design.md)

## Global Constraints

One local owner, review and land locally. No remote publication or model inference. No MCP schema changes, host grants, mandatory dependencies, new memory quotas, or edits to historical study data.

## Review Focus

- Rounding modes and JSON pointer rules must survive compact rendering.
- Search must not confuse CLI streams with granted file operations.
- Preserve earlier chunks, nested scopes, early results and alias branches.
- Do not leak compatibility boxes, builder caches or loop counters across resets.
- Compare large data byte-for-byte and measure the actual executable, not the Python coordinator.

### Task 1: Restore compact guidance

**Files:** `tools/agent_docs.py`, `tools/sync_stdlib.py`, `resources/agent`, `resources/stdlib.md`, `tests/test_agent_docs.py`.

**Interfaces:** Generated full, compact and topic docs, backed by the registry.

- [ ] Red: verify the served guide carries decision rules for every family, not just signatures.
- [ ] Green: render the rules once per family. `make test-agent-docs` must pass. Check the byte budget and examples, then commit.

### Task 2: Intent and companion topics

**Files:** `tools/agent_docs.py`, `compiler/apx_help.inc`, generated table and pages, `tests/test_agent_docs.py`, `docs/mcp-client-setup.md`.

**Interfaces:** `apodexis_find(query,limit)` and `apodexis_lookup(name)` keep existing schemas.

- [ ] Red: require correct first hits for missed phrases and companion URIs that actually resolve.
- [ ] Green: combine synonyms, intent evidence, exact spelling priority and cross-family references. Check all names, unrelated terms and repeated queries with `make test-agent-docs`, then commit.

### Task 3: Reclaim dead iteration storage

**Files:** `compiler/apx_qbe.c`, compiler loop analysis, `runtime/apx_runtime.c`, `runtime/apx_runtime.h`, arena helper, `runtime/stdlib/console.inc`, `tests/test_runtime_memory.c`, `tests/test_stream_memory.py`, `Makefile`, stream and native contracts.

**Interfaces:** Internal generated-code checkpoint and preservation helpers. Public values remain immutable.

- [ ] Red: run large copies and framed transforms under constrained memory against the existing release, with snapshot, early return and trap controls.
- [ ] Green: scope eligible streaming loops, avoid transient write copies, preserve carry and reject unsafe rewinds. `make test-stream-memory test-memory` must pass. Compare the same inputs against the prebuilt baseline and commit.

### Task 4: Integrated verification

**Files:** `CHANGELOG.md`, `docs/benchmarks.md`, local evidence.

**Interfaces:** Exact archived tree, installed release and isolated native client.

- [ ] Document measured scope. Run native, sanitizer, local execution, guide, stream, Kinetics, package and compatibility gates. Check the distribution via disposable Hermes, review and land the same tree.
