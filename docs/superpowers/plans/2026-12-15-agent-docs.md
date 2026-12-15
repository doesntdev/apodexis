# Agent-native documentation implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Provide short, discoverable agent guidance and compare four delivery methods on Astra.

**Architecture:** Generate committed docs and a bounded native reference table from the same definitions. Deliver through the existing MCP driver and frontend. Add a separate optional study reusing the pinned Phase 4 adapters.

**Tech Stack:** C99, stdio MCP, Python maintainer tools, Codex app-server.

**Spec:** [Agent documentation](../specs/2026-12-15-agent-docs-design.md)

## Global Constraints

One owner, local main, no push. No inference except gpt-6.3-astra. Keep compiler, worker, packaged server Python-free and default-denied. No private library writes. Preserve historical measurements.

## Review Focus

- Overlapping names and opaque identifiers must not get speculative repairs.
- Resources are allowlisted, not request-supplied paths. Reject embedded NUL and bad limits.
- Keep the exact JSON boundary, builder writeback, checked effects and result semantics.
- Do not feed hidden examples into prompts, search routing or repairs.
- Keep rejected, retried, incomplete and post-lock failures distinct, including usage.

### Task 1: Core, index and generated signatures

**Files:** `resources/agent/`, `tools/agent_docs.py`, `tools/sync_stdlib.py`, `compiler/apx_reference.inc`, `resources/language.md`, `tests/test_agent_docs.py`.

**Interfaces:** generated ApxDoc entries, allowlisted paths and a complete compact reference.

- [ ] Demonstrate missing resources, then generate every builtin and verify topic coverage, source examples, registry parity and stable regeneration. Run `python3 -B tools/sync_stdlib.py` and resource tests.

### Task 2: Native discovery, search and teaching

**Files:** `compiler/apx_driver.c`, `compiler/apx_frontend.c`, `compiler/apx_help.inc`, `Makefile`, catalog, MCP tests, consumer guides.

**Interfaces:** `apodexis_lookup(name)` and `apodexis_find(query,limit)` plus concise diagnostic messages.

- [ ] Prove discovery, lookup, ranking, typo and bad-argument controls on both server modes. Confirm native suites, ASan/UBSan and copied package after `make dist test-library-dist`.

### Task 3: Four-condition evaluation and delivery

**Files:** `benchmarks/agent_docs/`, `docs/benchmarks.md`, private receipt bundle.

**Interfaces:** frozen schedule, public prompt generator, isolated Astra recorder and offline audit.

- [ ] Validate bad and good controls, freeze and run the full schedule, reconcile every proposal and compare reports byte-for-byte offline.
- [ ] Review and merge the tested tree. Activate the qualified package in Hermes, recheck resource and tool behavior, and deliver measured findings with any limitations.
