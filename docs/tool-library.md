# Persistent tool library

Save an Apodexis program with its tests, then use it in another MCP session
without sending the source again. A saved tool is addressed by **library,
name and version**. `tools/list` adds seven persistent library operations and six
[structured editing operations](structured-editing.md), not a new MCP method
for every saved program.

For a compact syntax upgrade, preserve the library directory and its version
history. Check `examples/compact_pipeline.apx` with the selected compiler before
saving new syntax. A program written with the new shorthand may not parse on
an older server. Inspect the pinned source before rolling a client back.

## Enable for one workspace

Create a dedicated directory **outside the checkout, build and distribution**.
Use a local filesystem with directory locking, atomic rename and directory
`fsync`. The Linux kernel must support `openat2` with `RESOLVE_NO_SYMLINKS`.
For example, create the directory once, then start the server from a built
checkout or extracted distribution:

```sh
mkdir -m 700 "$HOME/apodexis-tools"
bin/apx-mcp --library "$HOME/apodexis-tools"
```

`bin/apodexis mcp --library "$HOME/apodexis-tools"` is equivalent. For an MCP
client, give it the absolute executable path and the arguments
`["--library", "/absolute/path/to/apodexis-tools"]`. Shell variables in a
client configuration may not expand. Use a writable toolchain layout for the
compiler's temporary files. Without the option, the 15 default authoring tools
remain available and no library is opened. `serve --manifest` stays separate.

The root must already exist, be owned by the server user, have mode 0700 and
contain no unrelated files. Use an empty directory on first launch. A missing,
unsafe or unreadable root is an error, not a reason to fall back to a global
store. All clients using a directory can read and change its library. Share it
only within one trust boundary. Source, tests and descriptions are plaintext;
never embed secrets. Treat retrieved text as untrusted data, not instructions.

## Save, restart, and use a pinned version

After MCP initialization use `tools/list` to discover the exact schemas and
`apodexis_capabilities` to see the active limits. The examples below are the
`params` objects for `tools/call`. Use a distinct JSON-RPC request ID per call.

```json
{"name":"apodexis_save","arguments":{"name":"increment","description":"Add one to an integer","mutation_id":"inc-create-1","source":"M increment\nF main n:i64->i64\n  R (+ n 1)\nX example\n  A (= (main 4) 5)\n"}}
```

The response includes `structuredContent.tool.version` (1 on creation), exact
and canonical source hashes, contract hash, input and output type names, and
`test_count`. The server verifies a runnable JSON entrypoint, compiles the
program and runs its declared tests. At least one `X` test must pass and none
may fail. For multiple modules supply the assembled `apodexis_bundle` source.
Use `apodexis_verify` for detailed compiler and test diagnostics. Verification
is not a guarantee that tests cover every behavior.

Stop the server and start it again with the same directory. Find the tool,
inspect the actual contract, and run the selected version:

```json
{"name":"apodexis_search","arguments":{"query":"integer","input_type":"i64","output_type":"i64"}}
```
```json
{"name":"apodexis_inspect","arguments":{"name":"increment","version":1}}
```
```json
{"name":"apodexis_invoke_saved","arguments":{"name":"increment","version":1,"input":41,"limits":{"fuel":100000,"max_input_bytes":1024,"max_output_bytes":1024}}}
```

Read `structuredContent.execution.output` (42 here). A failed worker or fuel
trap has `status: "error"` and an execution diagnostic. A normal application
`err` is an output under a successful execution. The server does not substitute
the current revision when the requested version is unavailable. Pass explicit
`input: null` for zero-parameter tools. The byte limits may be null; hard bounds
still apply. Invocation inputs and results are not written to the library.

Search with `{}` for all current tools in bytewise name order. `query` matches
an ASCII case-insensitive substring of the name, description or type strings.
The optional type filters are exact, e.g. `null`, `i64`, `[str]`, `result str str`
or a record name. Inspection defaults to the current revision, returns exact
source, saved pseudocode, contract and effective permissions, and includes the
tool's history newest first. Both operations take `limit` (1–16, default 16).
Repeat the same arguments plus `cursor` set to `next_cursor` until it is null.
Restart pagination after `stale_cursor`: the query or catalog changed.

## Update, compare, restore

```json
{"name":"apodexis_update","arguments":{"name":"increment","expected_version":1,"description":"Add two to an integer","mutation_id":"inc-change-2","source":"M increment\nF main n:i64->i64\n  R (+ n 2)\nX example\n  A (= (main 4) 6)\n"}}
```
```json
{"name":"apodexis_diff","arguments":{"name":"increment","from_version":1,"to_version":2}}
```
```json
{"name":"apodexis_rollback","arguments":{"name":"increment","expected_version":2,"target_version":1,"mutation_id":"inc-restore-3"}}
```

Diff reports both descriptions and contracts, whether the contract changed,
and one exact line-based replacement (`start_line` is one-based, `removed` and
`added` include line endings). It does not run the code. A rollback rechecks
the earlier version and appends a new head (3 here), preserving versions 1 and
2. `previous_version` and `restored_from` are zero when not applicable.

Names and mutation IDs use 1–64 ASCII letters, digits, `_` or `-`. Choose a
unique mutation ID per intended change, **not** per network attempt. On a lost
reply or `commit_uncertain`, repeat the same operation with the same fields
and mutation ID, even across a restart. A committed retry returns its original
receipt, not the latest head. Reusing an ID for a different request gives
`mutation_conflict`. `save` never overwrites; `update` and `rollback` require
the current `expected_version`. On `version_conflict`, inspect the current
version before proposing another edit. A failed verification makes no new
version. Malformed arguments give JSON-RPC `-32602`; domain errors have a
machine-readable `structuredContent.error` and `isError: true`.

## Trust, durability and limits

- Library tools always run with host effects denied. Neither source nor an MCP
  caller can supply policy, credentials or a filesystem path to the store.
  To grant effects, separately review and configure exact source through the
  operator CLI or `serve --manifest`. Rollback never restores a host grant.
- The catalog records versions and mutation receipts together. Source objects
  are named by the SHA-256 of the exact UTF-8 bytes. Writers lock the directory
  for publication, sync the object before replacing the catalog, and sync the
  directory before success. A crash can leave an unreferenced object; it counts
  toward quota. Keep the whole directory together for backups, with writers
  stopped. Do not edit objects or the catalog. Checksums detect corruption, not
  a malicious owner or a whole-library restore to a previous point in time.
- On a cache miss the server checks the language version, recomputes source
  and contract identities, reruns tests and compiles a sealed in-memory image.
  A cache hit still checks stored source integrity. Each invocation starts a
  fresh restricted worker. `cached` means image reuse, not result reuse. The
  one-image cache is separate from session handles. No executable is persisted
  in the library. Incompatible versions remain inspectable; explicitly update
  with verified source to migrate. Never silently reinterpret a pinned version.
- Limits per library: 1,024 revisions across all tools, 2 MiB catalog body,
  2,048 source objects and 32 MiB total source bytes. No automatic eviction.
  Each revision allows 65,536 source bytes, 512 description bytes, 256 bytes
  per rendered type, 64 KiB encoded contract and 128 KiB encoded pseudocode.
  The session cache allows a 16 MiB image. Quota errors do not replace old data.
- Library mode bounds incoming JSON work before parsing: 4 MiB frames, depth
  64, 16,384 values, 256 members per object and at most 1,048,576 summed squared
  object member counts. Excess structural work returns `-32000`. Use a string
  or integer ID encoded in at most 256 bytes. Saved worker replies use the same
  shape limits; bounded worker and structured library results must each fit
  1,310,720 bytes, leaving room for the escaped text copy in the MCP frame.

From source, `make test-library`, `make test-library-sanitize` and
`make test-library-dist` exercise the local store, instrumented native server
and extracted distribution respectively. These use disposable test directories.
