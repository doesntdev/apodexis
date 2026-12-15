# Standard library expansion — Phase 3

Goal: make recurring data workflows native and reusable via saved Apodexis tools. The first deliverable is the proposed standard-library roadmap. Future authoring comparisons, WebAssembly, GPU and a general event-driven application server are separate milestones; do not claim these from library tests.

## Contract

Preserve C99/QBE, deterministic evaluation, immutable values, the 0.1.11 identities for previous programs, explicit fuel and bounded storage. No default build/network dependencies beyond the existing native toolchain. Use a declarative, additive pure builtin table to bind concrete signatures, docs and opcodes without a new interpreter. Preserve previously valid program declarations when adding common builtin names. Write one runnable program per family plus negative cases. Run the existing suites and verify package + native Hermes against disposable libraries. No remote publish or live user-data mutation.

1. Collections: stable sort, reverse, unique, contains, sum/min/max, sort_by, group_by, index_by, filter with statically resolved unary predicates. Local map construction must not duplicate an entire map at every insert. Preserve duplicate and output semantics in a new row-diff application; leave frozen benchmarks untouched.
2. CSV: quoted/multiline fields, deterministic output, rectangular projection and typed flat record conversion. Reject malformed data explicitly. Do not grant host access to parse input.
3. Calendar: UTC and explicit-offset timestamps, ISO dates, calendar arithmetic and durations, never process locale/timezone.
4. Strings: bounded pattern and regex operations, formatting and documented normalization.
5. Math: checked exact decimals, rounding, aggregates/statistics and additional numeric functions.
6. Bytes: strict Base64 and hex, byte arrays and SHA-256.
7. Formats: bounded XML/YAML data profiles with explicit refusal outside the supported subset; JSON Pointer queries. No entity/network/file resolution.
8. SQLite: optional operator policy and fixed statements; deny by default, never accept guest SQL or database paths, keep ordinary MCP ungranted.
9. Compression: bounded gzip and ZIP data in memory; never extract paths on the host.
10. Streaming: process incremental chunks with explicit carry state and bounded output, including a real multi-chunk application without first reading the whole source into the worker.

## Design choices

Use statically compiled operations for data primitives rather than model calls or optional scripting adapters. Compiler statically checks syntax operands, including keys, named predicates and schema markers. Private immutable vector construction and sorting are preferable to quadratic repeated map copies. Keep external IO separate from pure parsing. Trusted, explicitly selected SQLite is a separate binary profile. Document actual supported formats, not blanket standards conformance. Data errors are returned as results; memory, depth, fuel and checked arithmetic exhaustion stay terminal.
