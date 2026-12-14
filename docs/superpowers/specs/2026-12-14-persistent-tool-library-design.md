# Persistent tool library — native authoring MCP, v1

**Approved · 2026-12-14 · base `a08e62a`**

## Objective

An agent saves a tested Apodexis tool once. A new session can find it, inspect
its source and contract, and run an exact revision on new input without asking
a model to write the code again. Updating or rolling back never invalidates a
previously pinned version. This extends [compiled tools](../../compiled-artifacts.md),
not the language, and does not change [operator serving](../../tool-serving.md).

## Approaches

The chosen direction is a local, content-addressed library without a new
service or database. Persisting native executables would avoid a cold compile
but add a new trust boundary for executable files and compiler upgrades.
Persisting source instead keeps the tool auditable and lets the installed
compiler enforce its current checks. SQLite would simplify indexing and
transactions but change the default dependency contract. Use private local
files and a single atomic catalog per library instead.

## Operator and agent contracts

Proposed activation: `bin/apodexis mcp --library /absolute/private/directory`
or `bin/apx-mcp --library /absolute/private/directory`. The operator provisions
an empty or existing library directory owned by the server user, mode `0700`.
All clients of that directory have the same read/write trust level. Use distinct
directories to isolate projects. No automatic global path, home scan or live
configuration changes. Invalid configured roots fail startup, never fall back.
Without the option, discovery and behavior stay at the existing 13 tools.
With it, discovery adds these seven operations and reports library limits:

| MCP tool | Contract |
|---|---|
| `apodexis_save` | Create a new name from a description and complete inline source, including embedded tests. Return version, source and contract hashes and passed test count. Never overwrite a name. |
| `apodexis_search` | List current versions, or search by name, description and checked input/output types. Return summaries in stable name order, with bounded pages and a continuation indicator. |
| `apodexis_inspect` | Select a name and optional version (default current). Return exact source, pseudocode, checked contract, test summary, effective permissions and paged version history. |
| `apodexis_invoke_saved` | Require name, exact version, JSON input and the existing explicit run limits. Return selected identity and the native execution record, distinguishing traps from application errors. No fallback to the latest version. |
| `apodexis_update` | Require name, expected current version, description and replacement source. Verify before appending a new immutable version; return its identity and whether the contract changed. |
| `apodexis_diff` | Compare two versions of the same tool. Show the actual source changes, including tests, and before/after descriptions and contracts. Do not execute either program. |
| `apodexis_rollback` | Require name, expected current version and earlier target version. Recheck the target, then append a new version referring to its contents and recording its origin. Do not delete or renumber history. |

Use closed, versioned schemas and require a valid request ID. Refuse unknown
fields, malformed names, embedded NUL in metadata/source, caller-selected
paths and policies. Bound response sizes including escaped compatibility text.
A page cursor is tied to the query and catalog revision; report a stale cursor
rather than mixing snapshots. Return machine-readable errors for conflicts,
missing versions, failed checks, quota, incompatible tools and corrupt storage.

## What a saved version means

- The server checks a runnable JSON entrypoint **and** runs the standard native
  verification path. Require at least one passing declared `X` test and no
  failures. Accept assembled inline bundles, not filesystem imports. Persist
  the exact submitted bytes, not a model's later copy. Tests are evidence of
  what was checked, not a proof of correctness.
- Each name has monotonically increasing versions starting at 1. Identity is
  scoped to the configured library and name. Record the exact and canonical
  source hashes, contract and its hash, language version, description, saved
  pseudocode, test summary and predecessor. Each change has a mutation ID
  provided by the caller, distinct from its JSON-RPC request ID;
  bind it to the operation and exact fields. Within the library, identical
  retries return the original receipt even after later updates; conflicting
  reuse fails. An old expected version cannot succeed after rollback.
- Store source by digest outside the build tree and verify the bytes actually
  consumed. Use an owner-only, versioned catalog with integrity checks. Take a
  cooperative process lock for publication, recheck version and quotas under
  the lock, make new content durable first, then publish history, current
  version and retry receipt together via atomic replacement and directory sync.
  An interrupted save exposes either the old or the complete new state. Reconcile
  an uncertain response by replaying the same mutation ID. Count orphaned data
  toward storage limits. Reject invalid state rather than resetting it.
- Restrict directory-relative I/O to server-generated names, disallow symlinks,
  hard-linked files and non-regular objects, and keep descriptors out of guest
  processes. Bound disk, catalog, version counts, parsing and comparison work.
  No automatic eviction. The operator and local filesystem are trusted; hashes
  do not defend against an owner rewriting the whole library.
- Before rollback or a cold invocation, require an exact language version
  match (not the MCP server build number). Check the stored bytes and require
  the current compiler to reproduce both the canonical source hash and the
  entrypoint contract hash. A digest mismatch on disk is corruption. A changed
  language version or changed compiler interpretation is `incompatible_version`:
  do not run the entrypoint, move the head, or substitute another revision.
  Search, inspection and diff still read intact historical snapshots. To migrate,
  explicitly update from the current head with source verified under the new
  language. Never rewrite the original version.
- Re-run declared tests before admitting a cold image or restoring a version.
  A compiler rebuild alone need not invalidate a tool if all checks still pass.
  Reuse bounded sealed in-memory images keyed by verified snapshot identity,
  not results or on-disk code. Check stored integrity on warm calls as well.
  Never evict or repurpose caller-owned compiled handles. Each invocation uses
  a fresh restricted worker. Do not persist invocation inputs or results.
- Saving is not authorization. No library call grants host access. A program
  requesting files, network or other effects still gets the normal denied
  result. An operator can separately review exact source for the existing CLI
  or manifest workflow. No grants, credentials or host configuration are
  imported. Source and descriptions are visible to library clients: do not put
  secrets in them.

## Integration and acceptance

Use native C99, libc and the existing QBE path. Keep storage in
`compiler/apx_library.c` and its private header, with `compiler/apx_driver.c`
owning protocol dispatch and compilation. Follow the existing C API ownership
style, e.g. `void apx_sha256(const void *data, size_t length, char hexadecimal[65]);`.
Publish input/output schemas under `resources/schemas/`, add native coverage
under `tests/`, and include usage instructions in the extracted distribution.
Exact on-disk encoding, finite quotas, cache policy, diff algorithm and internal
interfaces are builder choices; document the limits and boundary behavior.

Local acceptance, when authorized: `make all check test`, `make test-sanitize`,
`make dist`, plus the native MCP lifecycle against the extracted distribution.
Use disposable private stores and real stdio processes. Demonstrate:

1. Save the configuration validator; restart; search by purpose and contract;
   inspect exact source; execute different inputs without source resubmission.
2. Change one rule, compare revisions, invoke both, roll back, restart and
   confirm both old versions and the new current version remain available.
3. Race two writers against one version. Only one distinct edit wins. Retry
   after a lost reply; verify no duplicate version. Interrupt publication and
   confirm recovery. Reject stale updates, missing tests, failed checks,
   non-runnable entrypoints, corrupt content, unsafe paths and over-limit data.
4. Exercise denied effects, bounds and recovery after a failed invocation.
   Confirm no caller can change policy or write outside the store. Verify
   default authoring, session handles and configured serving remain unchanged.
5. Check a valid older-language snapshot and a changed contract independently.
   Both must remain inspectable but refuse invocation and rollback. Verify an
   explicit update can create a new runnable version without changing either.

**Not included:** remote registry, automatic publication, live MCP installation,
new host capabilities, a persistent native binary cache, language syntax changes,
background services or a new dependency. Those require separate decisions.
