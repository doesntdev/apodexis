# HTTP throughput implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans. Owner-only local review.

**Goal:** Reduce latency and copies, increase concurrency, and measure remaining cost.
**Architecture:** Independent native toolchain plus web consumer. Benchmark observer outside the shipped path.
**Tech Stack:** C99, Linux, QBE, Apodexis, Python test drivers.
**Spec:** docs/superpowers/specs/2026-12-15-http-throughput-design.md

## Global Constraints
Keep loopback only, no publication, 10M fuel, default 5 s deadline and 1 MiB per direction. Do not share a guest address space between clients. Preserve HTTP framing and exact bytes. Use the pinned original kit as the control.

## Review Focus
- Idle workers cannot retain listener or client descriptors.
- A blocked or failed connection must not poison subsequent grants.
- Views cannot dangle across loop arena rewinds or lose checked access.
- Cached templates cannot mix client values or expose private files.
- Performance comparisons must reject wrong bytes and include connection setup.

### Task 1: Single-use warm pool
**Files:** runtime/apx_server.inc, runtime/apx_cli.inc, runtime/apx_runtime.c, tests/test_tcp_server.py
**Interfaces:** tcp-v1 stream assignment. Test a ready PID before connect, fresh identity on replacement, no control descriptors, deadline, trap and rebind.
- [ ] Establish the failing test or measurement control before changing the target.
- [ ] Implement and verify with `make test-tcp-server` in its owning checkout. Expected: successful exit and complete checks.
- [ ] Review, record measured effects and commit only qualified changes.

### Task 2: Native measurements
**Files:** benchmarks/request_profile, generated native runtime observer
**Interfaces:** Measure time and bytes allocated by generated request stages and startup separately. Calibrate instrumentation bias and compare output.
- [ ] Establish the failing test or measurement control before changing the target.
- [ ] Implement and verify with `make test-request-profile` in its owning checkout. Expected: successful exit and complete checks.
- [ ] Review, record measured effects and commit only qualified changes.

### Task 3: Byte views
**Files:** runtime/apx_runtime.c, runtime/stdlib, tests/test_runtime_memory.c
**Interfaces:** Byte-backed arrays: exact bytes across slicing, copying, iteration rewind, output, quota failure and fallback.
- [ ] Establish the failing test or measurement control before changing the target.
- [ ] Implement and verify with `make test-memory test-tcp-server test-stream-memory` in its owning checkout. Expected: successful exit and complete checks.
- [ ] Review, record measured effects and commit only qualified changes.

### Task 4: Prepared web definitions
**Files:** apodexis-web/src/{server,web,router,template,pages}.apx and tests
**Interfaces:** Prepare routes and layout slots outside repeated request dispatch. Verify cold and persistent requests, custom layouts, unknown fields and escape handling.
- [ ] Establish the failing test or measurement control before changing the target.
- [ ] Implement and verify with `make test test-dist` in its owning checkout. Expected: successful exit and complete checks.
- [ ] Review, record measured effects and commit only qualified changes.

### Task 5: Readiness and concurrency
**Files:** runtime/apx_server.inc and tests/test_tcp_server.py
**Interfaces:** Bound queued clients and use readiness notifications; serve new traffic with idle peers, reap expired peers. Keep server-first protocols functional.
- [ ] Establish the failing test or measurement control before changing the target.
- [ ] Implement and verify with `make test-tcp-server` in its owning checkout. Expected: successful exit and complete checks.
- [ ] Review, record measured effects and commit only qualified changes.

### Task 6: Native specialization
**Files:** compiler/apx_qbe.c, runtime/apx_runtime.c and focused tests
**Interfaces:** Use measured hot operations; prove generated shape or runtime fast path. Preserve checked failures, fuel and memory safety.
- [ ] Establish the failing test or measurement control before changing the target.
- [ ] Implement and verify with `make test test-memory test-tcp-server` in its owning checkout. Expected: successful exit and complete checks.
- [ ] Review, record measured effects and commit only qualified changes.

### Task 7: Delivery
**Files:** both source trees and standalone kits
**Interfaces:** Verify cold packages and benchmark direct against original and peers. Review and land exact trees locally, then verify demo.
- [ ] Establish the failing test or measurement control before changing the target.
- [ ] Implement and verify with `make test-tcp-server test-agent-docs` in its owning checkout. Expected: successful exit and complete checks.
- [ ] Review, record measured effects and commit only qualified changes.
