# Astra authoring implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Conduct and audit the 120-trial single-model comparison.

**Architecture:** Optional Python controller; strictly separated prompts, public acceptance and locked scoring. Disposable compiler libraries and isolated candidate processes. Local-only receipts and offline verification.

**Tech Stack:** Python standard library, Codex app-server, native MCP, Node, Bubblewrap.

**Spec:** [Astra study](../specs/2026-12-14-astra-authoring-design.md)

## Global Constraints

Only GPT-6.3 Astra via Codex ChatGPT login; no paid key, model substitution, live user data or profile mutations. Preserve both release installations and existing benchmark evidence. Sole integrator and reviewer. Run from repository root. Paths below relative to `benchmarks/agent_authoring`.

## Review Focus

- Incomplete, reused or rerouted model turns cannot earn scores.
- Holdouts cannot enter generation or repair.
- False vs zero, extra fields, ordering differences and replay drift must fail.
- Broken candidate processes cannot influence other trials.
- Disclosure separates prompt context, cached inputs, public validation, source delivery and execution.

### Task 1: Freeze task contracts and execution adapters

**Files:** `corpus.py`, `adapters.py`, `tests/test_adapters.py`, `controls.py`.

**Interfaces:** `schedule()`, `tasks()`, `evaluate(...)` return serializable records.

- [x] Write and run failing tests for schedule, identity, refusal, validation, editing and replay.
- [x] Exercise each runner with known output and rejection controls, check source and shared fixture coverage; commit after `python3 -B -m unittest discover -s benchmarks/agent_authoring/tests -v` passes.

### Task 2: Pin and collect

**Files:** `astra.py`, `run.py`, `README.md`, `tests/test_protocol.py`.

**Interfaces:** use Task 1's records; write immutable protocol, attempt and result receipts.

- [x] Test model, lifecycle, attempt and holdout boundaries before implementation. Qualify the actual login and token events with an unrelated structured preflight.
- [x] Run the suite above; commit, pin inputs, and collect the frozen schedule. Stop on unknown identities or unrecoverable infrastructure without replaying proposals.

### Task 3: Audit and report

**Files:** `audit.py`, `report.py`, `tests/test_audit.py`, `tests/test_report.py`, `AUDIT.md`, `docs/benchmarks.md` (repo root), local report and evidence. Supplemental process resources: `RESOURCES.md`, `costs.py`, `meter.c`, `tests/test_costs.py`. Keep the frozen collector README unchanged.

**Interfaces:** verify Task 2's raw records without model calls, derive per-task and per-language outcomes.

- [x] Exercise corruption, missing sample, token and denominator controls. Verify each observed output against frozen data, reconstruct two byte-identical offline reports.
- [x] Check full coverage or name the blocked suffix. Run affected suite and diff checks; land reviewed source on local main, deliver the evidence and findings separately.
