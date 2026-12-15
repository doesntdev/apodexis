# Structured Editing Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Edit saved functions, types and tests through native authoring MCP and use both editing and persistence in Hermes.

**Architecture:** A checked frontend snapshot feeds an exact-span editor. Library dispatch retains bounded session drafts and reuses verification, publication and replay. Install only the verified distribution in the active profile.

**Tech Stack:** C99, QBE, existing MCP and JSON runtime, Hermes stdio.

**Spec:** [Structured editing](../specs/2026-12-14-structured-editing-design.md)

## Global Constraints

Keep 13 default tools, the existing 7 library tools, the 65,536-byte source limit and the denied host policy. No live server in the source tree. No remote publish or client-core edits.

## Review Focus

- Preserve comments, CRLF and similarly named fields or locals during rename.
- A second declaration cannot hide inside a replacement fragment.
- Reject stale drafts, missing preview and failing tests without appending history.
- Retry committed changes across restart, but never run an old draft under a new head.
- Verify the actual installed client, not merely the transport handshake.

### Task 1: Checked symbol graph and batch editor

**Files:** `compiler/apx_frontend.c`, `compiler/apx_frontend.h`, `compiler/apx_edit.c`, `compiler/apx_edit.h`, `tests/test_edit.c`, `Makefile`.

**Interfaces:** `apx_edit_index(const char *, ApxEditIndex **, char **)`, `apx_edit_apply(ApxEditIndex *, const ApxChange *, size_t, char **, char **, ApxEditIndex **)`, exact spans and resolved references. Root `main` must remain callable.

- [ ] Exercise `assert(!strcmp(candidate,expected))` for constructor, type marker, definition and call rewrites; reject fragment escape and ambiguous edits. Run `make test-edit` before implementation.
- [ ] Implement compiler snapshot ownership, symbol boundaries, read and impact paths, and original-coordinate edits. Run `make test-edit` to green and commit.

### Task 2: Native MCP lifecycle and package

**Files:** `compiler/apx_driver.c`, `compiler/apx_library_mcp.c`, `compiler/apx_library.h`, `resources/schemas/mcp-agent-catalog.v1.json`, `tests/test_library.c`, `Makefile`, `docs/structured-editing.md`, `docs/tool-library.md`, `README.md`, `CHANGELOG.md`.

**Interfaces:** consume Task 1 through `apx_library_call`. Expose the six names in the spec with closed schemas and `edit_id`, `expected_version`, `mutation_id` for commit.

- [ ] Witness `assert(tool_count == (enabled ? 26u : 13u))` fail. Test native read, stage, impact, preview, commit, pinned output, race, restart, replay and failures.
- [ ] Integrate the bounded draft cache, compiler check, tests, response admission and atomic publication. Document full examples and include them in the package.
- [ ] Require `make test-library-dist` plus source, sanitizer and clean tree checks to pass. Review and land locally.

### Task 3: Profile integration

**Files:** local installation only; profile-owned MCP connection and library outside the repository.

**Interfaces:** consume Task 2 via `bin/apx-mcp --library ABSOLUTE_DIRECTORY` and the supported Hermes MCP connection API.

- [ ] Verify absence of a conflicting server. Back up profile configuration and install only the verified extracted package. Check saved command and unrelated configuration equality.
- [ ] Exercise discovery and authoring through Hermes, read back versions and execution results from a new session. Verify `git status --short --branch` on the landed tree.
