# Changelog

Public source-release changes are recorded here.

## Unreleased

### Compact authoring and delivery · 2026-12-15

- Added expression functions, inline statements and match arms, guarded
  bindings, filtered projections and folds, field shorthand and checked
  updates. Ten short string names resolve to existing operations without
  replacing declared user functions or adding runtime permissions.
- Added `examples/compact_pipeline.apx`, an offline token profiler, a compact
  syntax chapter and seven editable browser examples. The browser runs a
  bounded subset. The full compiler and MCP reference list 287 built-ins.
- Recorded [matched Astra results](docs/benchmarks.md#compact-native-authoring--2026-12-15-utc)
  separately from prior studies. Neither token reduction target was met.
- Loopback TCP now prepares isolated workers and supports optional client-first
  readiness handling via `--connections`. The native runtime can borrow byte
  slices and join stream segments without changing value semantics.

### TCP and assets

- `asset_read` can read an operator-selected, bounded binary snapshot in TCP programs. No filesystem permissions are added to workers.

- `build --server` links a dedicated loopback TCP supervisor with bounded, isolated stream workers. See [startup and limits](docs/stdlib/tcp.md). The default JSON target, CLI streams and MCP remain separate.

### Agent reference and stream lifetimes

- The compact guide keeps all 286 signatures and adds decision rules, including decimal rounding modes, Unicode offsets, date clamping and JSON Pointer escaping. The full reference remains the default.
- Builtin search distinguishes standard streams from files and ranks actions with their operands. Related operations and topic URIs appear in existing details and family pages. No MCP schema change.
- Eligible streaming loops now reclaim temporary storage across iterations, including through helpers. CLI byte writes validate before emitting bounded blocks. Unbounded retained state still requires memory. See [scope and measurements](docs/benchmarks.md#streaming-copy-memory).

### Native applications

- Opt-in `build --cli` with UTF-8 arguments, application exit codes, raw streams and create-only named output. Existing JSON/MCP entrypoints stay separate.
- Finite floating-point and spatial math using system libm, endian-aware codecs and JSON fragment editing.
- Kinetics moved to its own project. Run `make animator` and `make kinetics-profile` from the Kinetics checkout. The compiler build, tests and distributions no longer include the application. Use `make test-native-cli` for the generic CLI, spatial math and wire-format checks.


### Agent documentation

- Added a single-page reference for all 202 builtins, a short core, topic index,
  library pages and guides for modules, effects and editing. The full references
  remain the default. Corrected stale sorting and SQLite guidance.
- Added read-only `apodexis_lookup` and `apodexis_find` to authoring MCP.
  Compiler diagnostics now suggest relevant signatures and common fixes.
- Fixed parse-error responses that could lose diagnostics over MCP when no
  canonical source hash existed.

### Native data standard library

- Added deterministic collection operations and local map construction,
  including static `filter` calls that participate in import and edit resolution.
- Added typed tables and CSV, Gregorian dates and timestamps, bounded regex,
  decimal math and statistics, checked bytes, SHA-256, XML/YAML profiles,
  JSON Pointer, gzip, ZIP and incremental record framing.
- Added separate v4 CLI policies for bounded UTF-8 file reads and optional
  read-only SQLite. No new mandatory external library or authoring grants.
  See [the guide and applications](docs/stdlib/README.md).

### Structured editing of saved tools

- With `--library`, inspect named declarations and dependencies, stage batches
  of top-level edits, preview test and contract changes, and atomically commit
  the verified candidate. No additional host grants or storage migration.
  See [the editing guide](docs/structured-editing.md).

### Persistent authoring tool library

- Opt in with `apx-mcp --library DIR` or `apodexis mcp --library DIR` to save,
  search, inspect, invoke, update, compare and roll back verified tools locally.
  Immutable source versions survive restarts; credentials, host grants, inputs,
  results and native images are not stored by the library. The default 13-tool
  server and operator serving remain separate. See [usage](docs/tool-library.md).

### Read-only repository briefing

- Appended pure `json_decode_fields` (57), selecting required declared struct
  fields recursively without relaxing strict decoding, JSON syntax, maps, tagged
  wrappers, ABI validation or resource/trap containment.
- Added native Apodexis `repo_brief`, fixed public GitHub GET policy/manifest,
  bounded pagination and explicit partial/error/rate metadata. The optional
  stdlib MCP CLI and loopback/oracle integration do not fetch/normalize APIs in
  Python or change default authoring authority. See [repo brief](docs/repo-brief.md).

### Operator-configured compiled MCP tools

- Added separate `apodexis serve --manifest` with operator-selected named tools,
  compile-once sealed images, compiler-derived strict schemas and fixed per-tool
  host/fuel/input/output/deadline limits. Default authoring MCP stays 13 tools
  without host authority; callers cannot submit source or grants.
- Added event-driven stdio/child supervision, bounded concurrent calls with no
  queue, actual cancellation and fresh COW broker state. Owned process groups,
  independent image/broker descriptors and parent-death cleanup retain native
  syscall restrictions.
- Clarified ten existing object-only authoring output-schema roots for current
  MCP client discovery, without changing accepted DTOs, tool names or authority.
- Added private origin/path/method-bound HTTP header snapshots and exact injected
  wire-budget accounting, with no ambient credentials or application-key grants.
- Added a checked API-to-report program and optional real MCP-client HTTP/HTTPS
  fixture demo with byte-exact file readback. No third-party API integration,
  crypto extension, GitHub CI, publication or speed claim. See [tool serving](docs/tool-serving.md).

### Application post-quantum encryption (CLI)

- Appended `pqc_seal` (1008) and `pqc_open` (1009), plus typed Body/Envelope
  wrappers. A separate optional static OpenSSL 4.1+ helper uses standard CMS
  ML-KEM-768/HKDF-SHA256/AES256-WRAP/AES256-GCM and strict DER profile validation.
- Added strict v3 named public/private-key grants, sealed snapshots, private-file
  grant-overlap refusal, bounded IPC/deadlines and authenticated-only plaintext
  release. Ordinary MCP/tests/standalone execution remain default-denied.
- Added operator-only `pqc-keygen`, real roundtrip/interop/refusal and sanitizer
  qualification targets, explicit `dist-pqc` packaging and upstream notices.
  Default compiler/pure-worker builds stay libc-only and never auto-download
  OpenSSL. See [post-quantum encryption](docs/post-quantum.md).
- Content authentication is not sender identity, signatures, replay protection,
  forward secrecy or FIPS validation. No publication or benchmark claim.

### Required hybrid post-quantum HTTPS (transport slice)

- Added operator policy v3, defaulting to `pq_required`, with explicit `standard`
  compatibility mode; v1/v2 retain their behavior and reject the new field.
- Required mode rejects plaintext grants and requires verified TLS 1.3,
  X25519MLKEM768 and TLS_AES_256_GCM_SHA384. Negotiated parameters and HTTP/1.1
  ALPN are checked before HTTP bytes; no downgrade, retries or redirects.
- Added separate `test-http-pq` real-CLI/native-loopback qualification and PQ
  sanitizer mode. Default builds remain libc-only; optional `http-tls` uses
  system OpenSSL, and unsupported required algorithms fail explicitly.
- This implements hybrid transport key establishment, not post-quantum
  certificate signatures or application encryption. No MCP activation,
  publication or benchmark result is implied.

### Curl-free native HTTP client (CLI)

- Appended `json_encode` (56) and `http_request` (1007), plus the ordinary typed
  Body/Header/Request/Response module and example. Finite typed JSON, reversible
  UTF-8/base64, ordered duplicate headers and separate trailers are supported.
- Added a bounded native libc HTTP helper, separate optional verified OpenSSL TLS
  helper, strict v2 operator grants/CA snapshots and deadline/child supervision.
  Legacy exact-URL GET remains separate; no curl/libcurl, retries or redirects.
- Added native HTTP/TLS fixtures, implementation sanitizer and explicit default/TLS
  bundle profiles. MCP, tests and verify remain denied; 13 tools and existing
  worker seccomp/FD3/sealed-image controls remain unchanged. No publication or
  benchmark result is implied. See [HTTP client](docs/http-client.md).
- Bound complete outbound heads (including managed fields) before connection,
  and reject oversized malformed request structures before JSON DOM allocation.
  Exact wire-boundary and malformed-document regressions cover both paths.

### Session-scoped compiled MCP tools

- Added `apodexis_compile`, `apodexis_invoke` and `apodexis_release` to the native
  MCP catalog, bringing discovery to 13 tools. Source tests are checked during
  compile, not executed; test/verify and ordinary CLI/run behavior stay separate.
- Retain sealed executable memfds and owned identity metadata under bounded
  per-session count/byte admission. Repeated invokes use fresh restricted workers
  without source rechecking/building or result memoization. Explicit release,
  EOF and controlled shutdown reclaim entries.
- Added strict schemas, operator-only startup limits, lifecycle/error regressions
  and targeted ASan/UBSan/leak coverage of the real MCP driver/store. Language,
  protocol, SDK and server versions are unchanged. No new performance ranking is
  claimed. See [compiled tools](docs/compiled-artifacts.md).
- Published a separate fixed native-MCP latency study with 31 scored calls per
  arm, original observations and offline reaggregation. Updated the website and
  client guide for 13 tools; historical cross-language tables retain their source.
  See [MCP reuse methodology](benchmarks/mcp_reuse/README.md).

### Native data-tooling follow-up

- Checked indexing of non-`i64` arrays now avoids constructing boxed integer
  indices, retaining bounds checks, evaluation order, fuel and resource limits.
- `(json_decode T document)` decodes strict JSON into eligible declared types
  and returns `result T str`. Imported records and nested arrays/maps work;
  resource exhaustion remains terminal rather than becoming a data error.
- The pure configuration validator in `examples/config_validator.apx` includes
  13 source-declared tests and 55 reproducible MCP input/limit cases. Its native
  MCP authoring and maintenance workflow is documented in `docs/config-validator.md`.
- Existing cross-language benchmark tables retain their original measured
  source attribution. These additions are not a new cross-language campaign.

### Initial public source release

- Experimental C99 compiler/runtime with a vendored QBE 1.3 backend for
  Linux x86-64/glibc native programs.
- Typed functions, structs, arrays, immutable maps, option/result values,
  checked builders, modules and source-declared tests.
- Canonical source identities, structured diagnostics, typed-hole context,
  guarded canonical repairs, JSON contracts and pseudocode.
- CLI tooling and a local stdio MCP interface for discovery, checking,
  verification and bounded native execution.
- Default-denied host operations with explicit operator-owned CLI grants for
  scoped files, named environment reads, clock, entropy and exact-URL HTTP GET.
- Native conformance/safety tests, sanitizer targets, relocatable distribution
  packaging, implemented references and runnable examples.

The implementation is experimental. See the [README](README.md) for dependencies,
implemented boundaries and limitations, and [SECURITY.md](SECURITY.md) for trust
and reporting guidance.
