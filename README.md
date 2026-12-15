# Apodexis

**Apodexis is an experimental general-purpose compiled language.**

Write typed programs, compile them to native executables, or run them locally
from source. The same toolchain exposes checking, diagnostics, repair and
controlled execution over MCP for agent workflows.

**Start here:** [Project website](https://apodexis.dev/) ·
[Playground](https://apodexis.dev/#playground) ·
[Compact syntax](https://apodexis.dev/spec/compact.html) ·
[Reader’s guide](https://apodexis.dev/spec/) ·
[Language specification](docs/specification.md) ·
[Initial setup](#initial-setup) · [Examples](#examples) ·
[Agent integration](#agent-integration-with-mcp) · [Persistent tool library](docs/tool-library.md) · [Serve reviewed tools](docs/tool-serving.md) · [Local benchmarks](docs/benchmarks.md) ·
[Repository briefing example](docs/repo-brief.md) ·
[Contributing](CONTRIBUTING.md) · [MIT license](LICENSE)

## Status

The working implementation is a **standalone C99 frontend and C runtime using
QBE 1.3 to produce native Linux x86-64/glibc executables**. Its language kernel
reports version `0.1.11`. This is an experimental project, not a production-readiness
or independently audited security claim.

## Purpose

Apodexis is designed for general-purpose programming by people and agents.
Its compiler separates the semantics of a program from the resource policy
of the environment running it.

The design puts these concerns in the normal authoring loop:

- **Check before running.** Explicit function signatures, typed values and structured
  diagnostics expose mistakes before an execution path reaches them.
- **Repair against compiler facts.** Diagnostics, expected types for typed holes,
  source locations and guarded repair objects are machine-readable interfaces.
- **Make behavior inspectable.** Canonical source, program identities, source tests,
  entrypoint contracts and deterministic pseudocode connect the authored program
  to the thing being reviewed and run.
- **Choose execution policy.** Local programs inherit system resources. Operators
  can request budgets; MCP and serving select a separate worker policy.
- **Grant effects deliberately.** Pure computation has no ambient file, network,
  environment, clock, entropy or process access. Supported host operations require
  an operator-owned policy and a trusted broker.

Apodexis is not a prompt language, an agent planner or an ML framework. It does not
contain a model or require an API key. Agent clients may use their own models to
write its source. The project does not claim that agents perform better with it
than with established languages without a suitable comparison.

## What works today

| Area | Implemented surface |
| --- | --- |
| Native compilation | Source → C frontend → QBE IL → assembly → native ELF. No interpreter or JIT fallback. |
| Language | Functions, structs, arrays, typed string-keyed maps, conditionals, loops, option/result values and matching, local builders, assertions and traps. |
| Authoring | Checked `row.field` and `rows[index]` reads, inferred unambiguous locals, `P` builder writeback, inline guards and loops, expression functions, guarded bindings, field shorthand, comprehensions and folds. Arithmetic and ordinary calls remain prefix expressions. |
| Pure libraries | Stable sorting, indexing, grouping, named filters, typed CSV/JSON, date and decimal operations, regex, bytes, SHA-256, archives, XML/YAML profiles and incremental framing. |
| Modules | Explicit imports/exports, sibling-file CLI resolution and inline MCP bundles. |
| Testing | `X` source tests; combined format/check/test verification; native conformance, regression and sandbox tests. |
| Agent tooling | Local stdio MCP discovery, language resources, structured checking, guarded canonical repairs, execution, contracts and pseudocode. |
| Compiled tools | Default authoring MCP: session-scoped sealed handles. Separate `apodexis serve --manifest`: named reviewed tools, generated typed schemas, fixed operator grants/limits, fresh calls and cancellation. No result memoization. |
| Host capabilities | Policy-controlled files, environment, clock, entropy and native HTTP(S), including required hybrid-PQ HTTPS. CLI-only v4 profiles for bounded file reads or optional read-only SQLite. Denied by default. |
| Application encryption | Optional ML-KEM-768/CMS authenticated encryption through named operator key grants; typed seal/open and operator-only key generation. |

Important limits remain. There is no browser/WASM target, GPU backend, built-in HTTP
server, general-purpose SQL interface, language-level event loop, package registry, LSP, general function
value or arbitrary host callback. General user-enum construction and
direct option/result and enum JSON inputs are not implemented (tagged option/result
map payloads are supported). The compiler's C API is not a
promise of a packaged, stable application-embedding library.

## Data processing

The [standard library guide](docs/stdlib/README.md) links each family to its
tested programs. To turn CSV text into an array of checked structs and filter
it by a named function, see [typed sales](examples/stdlib/typed_csv.apx).
The [indexed row diff](examples/stdlib/rowdiff_indexed.apx) detects duplicate
keys without scanning every pair of rows. These operations work in saved tools
without host permissions. Database queries and chunk reads are separate
operator-granted effects, not new authoring MCP permissions.

## Native applications

Use `bin/apodexis build examples/filecopy.apx --cli -o ./copy` to build a
standalone binary filter. Run `./copy --help` or pipe bytes through it. See
[native CLI, geometry and binary APIs](docs/stdlib/native-applications.md).
`make test-native-cli` checks command-line behavior and numeric codecs.

For a [loopback TCP server](docs/stdlib/tcp.md), build the same program with
`--server` instead of `--cli`. The operator must explicitly bind 127.0.0.1.
Each connection runs an isolated byte-stream handler. An optional `--asset-root`
provides a read-only startup snapshot via `asset_read`. `make test-tcp-server`
checks the separate profile. No HTTP parsing is built into the listener.

## Initial setup

### Requirements

The supported native deployment target is **Linux x86-64 with glibc**. Other QBE
architectures and native Windows/macOS/mobile deployments are not qualified by
this implementation.

For a source build, install:

- A C99 compiler, such as GCC or Clang.
- GNU Make.
- The standard platform assembler and linker, `as` and `ld`.
- The platform C library and development files.
- `tar`/gzip if you want to create or extract a distribution.

For example, on Debian/Ubuntu these development prerequisites are supplied by:

```sh
sudo apt-get update
sudo apt-get install build-essential binutils
```

No Python, Rust, Cargo, Node.js, LLVM, model download or package-manager install is
needed for the native compiler, MCP server or default native test suite. QBE is
vendored with its [license](third_party/qbe/LICENSE) and
[pinned provenance](third_party/qbe-provenance.json); the source build does not
fetch compiler dependencies. Native HTTP uses a first-party libc-only helper;
verified HTTPS is an explicit optional OpenSSL build (`make http-tls`). Neither
uses curl or libcurl. V3 policies default to required hybrid-PQ HTTPS.
Application encryption separately uses an optional static OpenSSL 4.1+ helper
(`make pqc PQC_OPENSSL_PREFIX=/absolute/path/to/verified-sdk`). Default builds and
pure workers use glibc (libc and libm). See the [HTTP client guide](docs/http-client.md)
and [post-quantum guide](docs/post-quantum.md) for keys, profiles and trust limits.

### Build from a source checkout

Clone the public source repository, then build and test from its root:

```sh
git clone https://github.com/doesntdev/apodexis.git
cd apodexis
make
make check
make test
```

The main executables are:

```text
bin/apodexis   command-line compiler and tooling
bin/apx-mcp    local stdio MCP server
```

The compiler finds QBE, support objects and reference data relative to the
checkout/distribution. Keep that layout together rather than moving only
`bin/apodexis` onto your `PATH`. Use a user-writable checkout/distribution:
native compilation creates temporary directories inside its `.build/` directory.

## First program

[examples/double_values.apx](examples/double_values.apx) doubles an input array and
contains its own tests:

```apodexis
M double_values

F main values:[i64]->[i64]
  L out (buf i64 (# values))
  E value values
    P out (* value 2)
  R (finish out)

X empty
  A (= (main []) [])

X signed_values
  A (= (main [1 -2 0]) [2 -4 0])
```

The same transformation has a compact spelling in the native compiler:

```apodexis
M double_values
F main values:[i64]->[i64] = [E value values : (* value 2)]
```

The compiler sizes a checked builder from the array and visits elements in order.
The formatter shows the expanded form with generated local names. Use the
[compact form reference](resources/language.md#compact-forms-optional-same-checked-prefix-canonical-expansion)
for filters, folds and early returns. The optional [token profiler](tools/token_profile.py)
counts source and JSON separately (Python with `tiktoken==0.14.0`):
`python3 tools/token_profile.py examples/compact_pipeline.apx`. It does not invoke a model.
In [108 matched Astra trials](docs/benchmarks.md#compact-native-authoring--2026-12-15-utc),
the compact workflow used 8.50% fewer provider output tokens per success than
the previous Apodexis workflow, but 27.52% more than Python. The trials used
specific builds and guides; the figures are not per-program guarantees.

Verify the original example and run the supplied JSON input:

```sh
bin/apodexis capabilities
bin/apodexis check examples/double_values.apx --json
bin/apodexis verify examples/double_values.apx --json
bin/apodexis run examples/double_values.apx --input fixtures/double_values/values.input.json --json
```

The fixture is exactly `[1, -2, 0]`. A successful run returns a structured JSON
envelope with `status: "ok"` and `output: [2, -4, 0]`, not just a bare array.
`check` does not execute the program; `verify` combines formatting, checking and
its declared `X` tests. Still run representative inputs through `main`.

A few rules make the syntax less surprising:

- `M` declares the module, `F` a function, `L` a local and `R` a return.
- `E value values` iterates values. `P out expression` appends to a builder and
  replaces that binding with its updated value; it does not mutate aliases.
- Use two-space indentation. Each statement/expression occupies one physical
  line; parentheses do not provide multiline continuation.
- Ordinary calls/operators are prefix, such as `(* value 2)` or `(helper input)`.
  Field and array reads can use `row.id` and `rows[index]`.
- Keep function signatures explicit. Infer straightforward locals, but retain
  annotations for ambiguous empty arrays or variant constructors.
- `X` declares a test and `A` asserts a boolean. A successful empty test list is
  not evidence that the program does the right thing.

Read the [implemented syntax](resources/language.md), [types and JSON ABI](resources/types.md)
and [standard library](resources/stdlib.md) for the complete supported surface.

## JSON entrypoints and results

- `main` has zero parameters or one explicitly typed parameter. Helpers may have
  multiple parameters, and source tests call helpers directly.
- A zero-parameter `main` uses absent/null JSON input: omit CLI `--input`, or send
  `"input": null` to MCP. Null is not a language value or a typed-parameter default.
- Inputs accept bool, i64, finite f64, strings, homogeneous arrays, typed maps as
  JSON objects and structs as exact-field JSON objects. Numeric strings, missing
  or extra struct fields, and option/result/enum inputs are rejected.
- Scalars, arrays, maps and structs encode as JSON values. Option/result outputs
  are tagged objects: for example, `{"tag":"some","value":7}`,
  `{"tag":"none"}`, `{"tag":"ok","value":7}` or
  `{"tag":"err","error":"reason"}`. Builders cannot cross the JSON boundary.
- Use `contract SOURCE --json` or MCP `apodexis_explain` to inspect the actual
  input/output contract. A static check or source test does not establish that
  a function is compatible with the JSON entrypoint ABI.

See the [types and JSON ABI reference](resources/types.md) for exact rules.

## Examples

| Example | What it demonstrates |
| --- | --- |
| [Hello](examples/hello.apx) | A zero-input tool and a source test. |
| [Double values](examples/double_values.apx) | Typed JSON array input, iteration, checked arithmetic and builder writeback. |
| [Row diff](examples/rowdiff.apx) | Structured input/output, deterministic added/removed/changed IDs, and duplicate handling. |
| [Compact authoring](examples/compact_authoring.apx) | Postfix reads, local inference and immutable builder snapshots. |
| [Compact pipeline](examples/compact_pipeline.apx) | Guarded JSON decoding, a filtered projection, shorthand record fields, a checked fold and inline updates. |
| [Configuration validator](examples/config_validator.apx) and [usage/maintenance](docs/config-validator.md) | Typed JSON document decoding, strict nested configuration checks, accumulated domain errors and native-MCP maintenance. |
| [File report](examples/file_report/main.apx) and [report module](examples/file_report/report.apx) | Imports/exports, maps, strict parsing and explicitly granted file operations. |
| [Application encryption](examples/pqc/main.apx) and [typed module](examples/pqc/pqc.apx) | CMS ML-KEM-768 seal/open with separate operator public/private-key grants; [setup and limits](docs/post-quantum.md). |
| [HTTP response](examples/http_hello.apx) and [static response data](examples/web_static.apx) | Request/response values and asset selection as data transformations, **not running HTTP servers**. |

For a less trivial pure tool:

```sh
bin/apodexis run examples/rowdiff.apx --input fixtures/rowdiff/changed.input.json --json
bin/apodexis test examples/rowdiff.apx --json
bin/apodexis explain examples/rowdiff.apx --json
bin/apodexis pseudocode examples/rowdiff.apx
```

The changed fixture reports ID `a` as changed, with no additions or removals.
For real file I/O, follow the [capability-policy walkthrough](docs/capabilities.md).

## Command-line reference

Source commands below take `SOURCE`, a source path; `-` reads source from stdin.
Run from the source or extracted distribution root, or use an absolute compiler
path while keeping its distribution intact.

| Command | Purpose |
| --- | --- |
| `fmt SOURCE` | Print canonical source; never overwrite the source file implicitly. |
| `check SOURCE --json` | Return static diagnostics without executing the program. |
| `test SOURCE --json` | Compile and run source-declared tests. A host-compatible `main` is not required just to test helpers. |
| `verify SOURCE --json` | Return the combined format, check/repair and declared-test verdict. |
| `run SOURCE --input INPUT.json --json` | Compile and run the JSON entrypoint. Omit `--input` for a zero-parameter `main`. |
| `explain SOURCE --json` | Describe checked source and function/type facts. |
| `contract SOURCE --json` | Describe the entrypoint's JSON input/output contract. |
| `pseudocode SOURCE` | Print a deterministic, non-authoritative readable projection. |
| `bundle SOURCE` | Assemble explicit sibling modules into a single source; `--json` returns a structured bundle. |
| `emit-qbe SOURCE -o NEW.ssa` | Write checked QBE IL to a new artifact path. |
| `build SOURCE --cli -o NEW_EXECUTABLE` | Build an argv/stream application with application exit status. |
| `build SOURCE --server -o NEW_EXECUTABLE` | Build a bounded, loopback-only TCP service. |
| `build SOURCE -o NEW_EXECUTABLE` | Build a native ELF executable at a new path. |
| `capabilities` | Report the current native backend, target and tooling surface. |
| `pqc-keygen ABSOLUTE_NEW_DIRECTORY --json` | Operator-only ML-KEM-768 key generation with the optional crypto helper; no language/MCP key generation. |
| `mcp` | Serve the local stdio MCP interface. |

`build` and `emit-qbe -o` refuse to overwrite an existing artifact. For example,
after building the compiler, choose unused output paths:

```sh
bin/apodexis emit-qbe examples/hello.apx -o .build/hello.ssa
bin/apodexis build examples/hello.apx -o .build/hello
printf 'null\n' | .build/hello
```

The generated program reads one JSON input from stdin and writes a structured
execution result. It needs a compatible Linux kernel and platform C library, not
the compiler, QBE, source file or repository. It is not a persistent application
server. Host effects remain denied without an appropriate trusted broker channel.

Local `run`, `test`, `verify` and ordinary JSON/CLI executables do not impose the
worker's JSON byte, allocation, arena backing, CPU, wall time, address-space,
stack, output file-size or fuel budgets. OS limits, available memory, checked
sizes, nesting and recursion guards still apply. The JSON entrypoint reads one
whole document, not a binary stream. Compiler source limits, individual format
limits and broker permissions are independent of execution resources.

Use `--fuel`, `--max-input-bytes` (normalized JSON) and `--max-output-bytes`
(encoded result) for explicit budgets. `--bounded` on `run`, `test`, `verify`
or when invoking a new executable opts into the worker policy. For example:

```sh
bin/apodexis run examples/rowdiff.apx --input fixtures/rowdiff/changed.input.json --fuel 100000 --max-input-bytes 1048576 --max-output-bytes 1048576 --json
```

The CLI supervisor also sets a deadline in bounded mode. Direct executables
have no supervisor: use an external timeout if a wall deadline is needed.
Programs built with an older runtime must be rebuilt. Use `make test-local-execution`
for local and worker policy regressions (Python 3, Linux, over 512 MiB available).

### Success, application errors and exit codes

Inspect both the command verdict and the returned value. A well-executed program
can return an ordinary `result` error value, such as
`{"tag":"err","error":"duplicate id in before"}`, while the execution envelope
still has `status: "ok"` and exit code zero. That differs from an ABI error,
assertion failure, resource failure or runtime trap.

| Exit code | Meaning in the native CLI |
| --- | --- |
| `0` | The requested operation succeeded; inspect application-level result values separately. |
| `1` | `test` did not return a successful test verdict. |
| `2` | A check, verification or execution operation failed, or source failed backend validation. |
| `64` | Usage/argument error or invalid operator capability policy. |
| `66` | A requested source/input file was unreadable or exceeded its accepted read limit. |
| `70` | An explicit `build` failed in the host toolchain, or the driver encountered an internal fatal error. |
| `73` | A requested output artifact could not be created, including an existing output path. |
| `74` | An execution result could not be written to stdout. |

## Agent integration with MCP

Apodexis serves MCP `2025-11-25` over local newline-delimited stdio JSON-RPC.
Launch **the absolute path to `bin/apx-mcp` with no arguments**. It needs no API key,
network server, package-manager wrapper or separate interpreter.

For a client using the common `mcpServers` configuration shape:

```json
{
  "mcpServers": {
    "apodexis": {
      "command": "/absolute/path/to/apodexis/bin/apx-mcp",
      "args": []
    }
  }
}
```

Replace the placeholder with your real absolute path. Configuration formats differ
by client; see the [Hermes, Claude and Codex client guide](docs/mcp-client-setup.md).
Use a finite client tool timeout of about 130 seconds where supported, separate
from connection/startup timeouts. Each compilation/execution subprocess has a
30-second deadline, but one call can contain several subprocesses. Dispatch is
serial, and cancellation does not interrupt an in-flight worker. stdout is
reserved for JSON-RPC.

### Agent authoring loop

1. Discover `tools/list`, capabilities and resources. By default read
   `apodexis://spec/language`, `apodexis://spec/types` and `apodexis://spec/stdlib`.
   For less context, choose the [single-page guide](resources/agent/spec/compact.md)
   or [core](resources/agent/spec/core.md) plus [topic index](resources/agent/spec/index.md).
   See [lookup examples](docs/mcp-client-setup.md#agent-reference) and the
   [documentation comparison](docs/benchmarks.md#agent-documentation).
2. Write complete source with useful `X` tests. For multiple modules, use
   `apodexis_bundle` with inline module sources first.
3. Call `apodexis_verify` and inspect its combined verdict and nested diagnostics.
4. Correct the source, or explicitly apply an unchanged compiler-issued repair
   with the current exact `source_text_hash`. Verify the resulting source again.
5. Inspect the entrypoint contract and run representative JSON inputs with
   explicit fuel/input/output limits. Retain the exact final source and result.

| Tool | Role |
| --- | --- |
| `apodexis_capabilities` | Discover the implemented backend and operations. |
| `apodexis_lookup` | Look up a builtin by exact name. |
| `apodexis_find` | Find builtins by goal or spelling. |
| `apodexis_format` | Canonicalize source and return exact-text/canonical identities. |
| `apodexis_check` | Return diagnostics, typed-hole context and compiler-issued repairs. |
| `apodexis_explain` | Inspect checked module facts and the JSON entrypoint contract. |
| `apodexis_test` | Run declared source tests. |
| `apodexis_verify` | Combine formatting, checking and source tests. |
| `apodexis_run` | Execute checked source with JSON input and explicit limits. |
| `apodexis_apply_repairs` | Apply selected current repairs to exact source, returning revised inline source. |
| `apodexis_pseudocode` | Render checked source for human review. |
| `apodexis_bundle` | Resolve explicitly supplied inline modules. |
| `apodexis_compile` | Check source and compile main once into a session-scoped sealed artifact; source tests are not executed. |
| `apodexis_invoke` | Execute a retained artifact with fresh worker/input/limits, without rechecking or rebuilding. |
| `apodexis_release` | Close a known active artifact and free its session count/byte charge. |

To save tools across sessions, start `bin/apx-mcp --library /absolute/private/directory`
with an existing, dedicated directory owned by the server user (mode `0700`).
This adds `apodexis_save`, `apodexis_search`, `apodexis_inspect`,
`apodexis_invoke_saved`, `apodexis_update`, `apodexis_diff` and
`apodexis_rollback`. The same server also offers [structured editing](docs/structured-editing.md):
`apodexis_symbols`, `apodexis_read_symbol`, `apodexis_edit`, `apodexis_impact`,
`apodexis_preview` and `apodexis_commit_edit`. Preview runs the tests without
publishing. Verified source and tests persist, not native executables
or grants. See the [save, restart and invoke example](docs/tool-library.md).

`apodexis_run` requires inline `source`, JSON `input` and a `limits` object.
Include all three limit fields: `fuel`, `max_input_bytes` and `max_output_bytes`.
For example, use `{"fuel":100000,"max_input_bytes":1048576,"max_output_bytes":1048576}`.
Byte limits may be null to omit that caller-selected cap; hard runtime and worker
bounds still apply. Send JSON null for a zero-parameter entrypoint's `input`.

For repeated use, verify the source tests, call `apodexis_compile` with exactly
`source`, then call `apodexis_invoke` with its returned `artifact_id`, `input` and
unchanged explicit `limits`. Release the handle with `apodexis_release` when done.
Handles belong only to that MCP session; the default store is 8 artifacts / 64 MiB
of ELF and owned metadata. Compile does not execute source tests or grant host
authority. See [compiled tools](docs/compiled-artifacts.md) for responses,
operator-only limits and lifetime. These are MCP tools, not new CLI commands.

### Serve reviewed tools with fixed authority

Use `bin/apodexis serve --manifest /absolute/path/to/tools.json` for a separate
operator-configured tool server. It compiles the selected programs at startup,
exposes their checked input/output schemas, and applies per-tool policies and
budgets. Callers supply only `input`; they cannot upload source or grant effects.
HTTP credentials can stay in origin/path/method-bound broker snapshots rather
than in authored code or model input. Application-key operations remain disabled
in this mode.

The [serving guide](docs/tool-serving.md) includes strict manifests, cancellation
and failure behavior, and an [API-to-report program](examples/http_client/report.apx).
An optional [real MCP client demo](examples/http_client/demo_report.py) exercises
an authenticated owned HTTP/HTTPS fixture, typed decoding and exact file readback.
It does not require or claim a third-party API account/integration.

### Measured compiled-tool reuse

A fixed configuration-validator input measured these native MCP round trips:

| Operation | Median ms |
| --- | ---: |
| Compile | 19.371 |
| Cached invoke | 1.202 |
| Source-per-call run | 17.466 |

This author-produced, one-host run used five warmup rounds and 31 scored calls per
arm. Cached invoke used 93.12% less median request time than source-per-call run here,
including JSON/IPC/worker overhead. It is not core speed, a language ranking or a
whole-agent speedup. [Original samples, exact source and protocol](benchmarks/mcp_reuse/README.md)
keep this study separate from the [older cross-language tables](docs/benchmarks.md).

The native repair mechanism currently supplies guarded canonical-source
replacement, not arbitrary semantic program synthesis. Repairs never silently
write host files. MCP source/input is inline and cannot self-grant host access.

## Determinism, identity and security boundaries

- **Pure computation:** checked values, explicit evaluation, canonical formatting,
  deterministic map ordering and fuel accounting make runs inspectable within the
  supported implementation. This is not a cross-platform bitwise floating-point
  parity guarantee.
- **Program identity:** `source_text_hash` identifies exact authored text where
  exposed; `source_hash` identifies canonical source. Short authoring forms can
  share an identity with their exact canonical expansion. A hash is not a proof of
  correctness or a record of all inputs, compiler versions, limits or host effects.
- **Values:** arrays, records, maps and builders preserve immutable snapshots.
  Updating a local binding does not mutate its old aliases.
- **Workers:** native execution uses Linux seccomp. Workers cannot directly open
  files, use sockets or create processes. MCP and serving retain their independent
  execution and transport budgets; the local CLI is not a resource sandbox.
- **Effects:** an operator-owned CLI `run --capabilities policy.json` can grant
  narrow brokered file/environment/time/entropy, HTTP client and named-key crypto
  operations. These host observations/effects and encryption randomness are not deterministic. No policy means no grants; source tests,
  verification, normal MCP calls and standalone programs without a trusted broker
  channel remain ungranted.
- **Trust:** the native compiler, runtime, broker, QBE and operating system are
  trusted components. A language designed for constrained code is not a guarantee
  against implementation defects or a replacement for operational isolation.

See [host capability policies](docs/capabilities.md), the
[backend boundaries](docs/qbe-native-backend.md#boundaries), and the
[security policy](SECURITY.md). Do not use this experimental implementation as the
sole boundary for hostile production workloads.

## Distribution

Build a relocatable native toolchain bundle:

```sh
make dist
```

The output is `.build/apodexis-linux-amd64.tar.gz`. It contains the native compiler
and MCP executables, QBE, prebuilt support objects, reference data, examples,
fixtures and license notices. Follow the [binary distribution guide](docs/binary-distribution.md)
for extraction and use. `make dist-http` explicitly adds the system TLS helper;
`make dist-pqc PQC_OPENSSL_PREFIX=/absolute/path/to/verified-sdk` adds both HTTP
helpers and the static crypto helper with its license/provenance. Default `dist`
excludes optional helpers even when they were previously built.

To compile Apodexis source with that bundle, install the platform C library,
glibc linker-development files (typically `libc6-dev` on Debian/Ubuntu) and standard
`as`/`ld`. Keep its `.build/` directory writable. With those prerequisites present,
the installed compiler needs no C compiler or package download. Building Apodexis
itself from source still requires the C development prerequisites above. Merely
running a generated application needs the compatible kernel/runtime C library,
not the development files or compiler bundle.

## Development and verification

```sh
make check
make test
make test-sanitize
make test-compiled-artifacts-sanitize
make dist
```

The native suite covers parser/checker behavior, libraries, module resolution,
JSON boundaries, canonical identities, diagnostic transport, source tests,
MCP discovery/execution, capability policies and kernel restriction probes.
The sanitizer target uses the developer C compiler's AddressSanitizer and
UndefinedBehaviorSanitizer support; that instrumentation is not a consumer
runtime dependency.

Run these checks locally before submitting compiler or runtime changes. Verify
the extracted distribution after packaging changes. This repository does not run
CI on GitHub; report the commands actually executed and their results.

## Documentation and project layout

- [Current language specification and reading order](docs/specification.md).
- [Syntax](resources/language.md), [types/JSON ABI](resources/types.md) and
  [builtins/host operations](resources/stdlib.md).
- [Native backend, compiler C API and boundaries](docs/qbe-native-backend.md).
- [MCP client setup](docs/mcp-client-setup.md) and [compiled-tool lifecycle](docs/compiled-artifacts.md).
- [Host capability walkthrough](docs/capabilities.md), [HTTP client](docs/http-client.md)
  and [post-quantum encryption/keys](docs/post-quantum.md).
- [Documentation index](docs/README.md).
- [Public changelog](CHANGELOG.md), [contribution guide](CONTRIBUTING.md) and
  [security policy](SECURITY.md).

```text
compiler/       C frontend, checking, canonicalization, QBE lowering, CLI/MCP and broker
runtime/        C value/JSON runtime and native startup support
resources/      Implemented language references and protocol catalog/schemas
examples/       Runnable Apodexis programs, including a multi-file report tool
fixtures/       Example and conformance inputs/expected outcomes
tests/          Native C verification suite
third_party/    Vendored QBE; optional OpenSSL license and provenance
docs/           Current specification, integration, capability and installation guides
```

## Troubleshooting

| Symptom | Check |
| --- | --- |
| `make` cannot find `cc`, `as` or `ld` | Install the source-build prerequisites; build on Linux x86-64/glibc. |
| A moved compiler cannot find QBE or reference data | Restore the whole checkout/distribution layout, not just the executable. |
| Native compilation cannot create a build directory or link `-lc` | Keep the distribution's `.build/` writable and install the glibc linker-development files. |
| `build` refuses an output | Choose a new writable artifact path; existing artifacts are intentionally not overwritten. |
| A host call returns `capability_denied` | That is the default. Review a minimal operator-owned CLI policy; MCP/tests do not grant effects. |
| Typed JSON input is rejected | Inspect `contract`/`explain`; missing/extra fields, numeric strings and unsupported variant input are not accepted. |
| MCP discovery fails or output is not JSON-RPC | Use the absolute server path directly, with no stdout banner, and refresh the client's discovery. |
| A run exhausts fuel or another bound | Inspect its diagnostic and input size; changing a limit is an explicit caller decision, not an automatic retry. |

## Contributing

Contributions are welcome, especially small reproducible bug reports, useful
programs, stronger conformance tests, precise diagnostics and clearer agent-facing
interfaces. Start with [CONTRIBUTING.md](CONTRIBUTING.md) for setup, testing,
architecture constraints and the pull-request checklist.

Discuss language, target, ABI or capability-policy changes before a large
implementation. Preserve canonical identity and technical compatibility tests;
new capabilities need implemented behavior, documented boundaries and tests.
Report sensitive issues using [SECURITY.md](SECURITY.md), not a public exploit dump.

## License

Apodexis first-party code and documentation are available under the
[MIT License](LICENSE). QBE retains its own MIT copyright/notice. See
[third-party notices](THIRD_PARTY_NOTICES.md) for attribution and dependency scope.
