# Token efficiency implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Spend fewer model tokens per correct tool.

**Architecture:** Lower into checked statements and keep the existing canonical/runtime pipeline. Use separate offline and hosted measurements.

**Tech Stack:** C99/QBE, Python 3, tiktoken 0.14.0, Astra via Codex.

**Spec:** docs/superpowers/specs/2026-12-15-token-efficiency-design.md

## Global Constraints

Preserve old source hashes and denial semantics. Depth 64. Keep historical harnesses immutable. No public or active-client changes.

## Review Focus

Check generated-name capture, hidden depth, eager side effects, aliases that mask declarations, and rejected proposals disappearing from totals.

---

### Task 1: Offline token attribution

**Files and interfaces:** tools/token_profile.py and tests/test_token_profile.py: separate raw o200k_base from compact JSON; check line attribution, Unicode and frozen identity.

- [ ] Pin a failing test or negative control first and observe the rejection.
- [ ] Implement in the owning layer and verify against the spec using the offline tokenizer tests. Expected: all checks pass, empirical targets reported separately.
- [ ] Review and commit the scoped change.

### Task 2: Inline control flow

**Files and interfaces:** compiler/apx_frontend.c and tests/test_authoring_syntax.c: lower single statements and expression functions. Compare IL and reject malformed mixed blocks.

- [ ] Pin a failing test or negative control first and observe the rejection.
- [ ] Implement in the owning layer and verify against the spec using the equivalent-source native gate. Expected: all checks pass, empirical targets reported separately.
- [ ] Review and commit the scoped change.

### Task 3: Checked comprehensions

**Files and interfaces:** compiler/apx_frontend.c, compiler/apx_compact.inc and tests/test_authoring_syntax.c: lower R and typed L projections. Test filtered traps, collisions, depth and array literal compatibility.

- [ ] Pin a failing test or negative control first and observe the rejection.
- [ ] Implement in the owning layer and verify against the spec using the equivalent-source native gate. Expected: all checks pass, empirical targets reported separately.
- [ ] Review and commit the scoped change.

### Task 4: Guarded binding

**Files and interfaces:** compiler/apx_compact.inc and tests/test_authoring_syntax.c: wrap the continuation in exhaustive cases. Verify option, result, propagation, rejected bad arms and deep chains.

- [ ] Pin a failing test or negative control first and observe the rejection.
- [ ] Implement in the owning layer and verify against the spec using the equivalent-source native gate. Expected: all checks pass, empirical targets reported separately.
- [ ] Review and commit the scoped change.

### Task 5: Measured vocabulary

**Files and interfaces:** compiler/apx_frontend.c, compiler/apx_compact.inc, tests/test_agent_docs.py: resolve short calls after declarations, validate token gains and shadowing.

- [ ] Pin a failing test or negative control first and observe the rejection.
- [ ] Implement in the owning layer and verify against the spec using the native and MCP gates. Expected: all checks pass, empirical targets reported separately.
- [ ] Review and commit the scoped change.

### Task 6: Semantic compression and delivery

**Files and interfaces:** compiler/apx_compact.inc, tests/, resources/, examples/ and tools/site/guide.md: lower checked folds, record puns and updates. Exercise native/MCP, synchronize docs and package.

- [ ] Pin a failing test or negative control first and observe the rejection.
- [ ] Implement in the owning layer and verify against the spec using the native suite and relocated package. Expected: all checks pass, empirical targets reported separately.
- [ ] Review and commit the scoped change.

### Task 7: Matched authoring campaign

**Files and interfaces:** benchmarks/token_efficiency/: freeze both distributions and Python controls; check bad receipts, run and audit every attempt, document targets.

- [ ] Pin a failing test or negative control first and observe the rejection.
- [ ] Implement in the owning layer and verify against the spec using the sealed receipt audit. Expected: all checks pass, empirical targets reported separately.
- [ ] Review and commit the scoped change.
