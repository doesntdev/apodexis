# Structured editing over MCP

Use the [private tool library](tool-library.md) to change a named declaration
without sending the entire program again. These six operations are available
only on `apx-mcp --library DIR` or `apodexis mcp --library DIR`. The plain server
and operator-approved tools do not expose them. No file path, policy or host
grants are accepted. This is separate from compiler-issued formatting repairs.

## Compact source and rename sites

Send the exact authored declaration, including an expression body if present.
Preview shows source edits, not the generated builder or match tree. Renaming
a type used by a projection rewrites its annotated source site once. Inspect
changes to names like `trim`: a user declaration takes precedence over a
short string call. Use the canonical `str_trim` when the built-in is intended.

## Try an edit

Each example is the `params` object of an MCP `tools/call` request after
initialization. First save a small tool in a new private library:

```json
{"name":"apodexis_save","arguments":{"name":"clamp","description":"Limit an integer to the service maximum","mutation_id":"clamp-initial","source":"M clamp\nF ceiling->i64\n  R 100\nF main n:i64->i64\n  ? (> n (ceiling))\n    R (ceiling)\n  R n\nX below\n  A (= (main 12) 12)\n"}}
```

Discover declarations, retrieve just the helper, and find its callers:

```json
{"name":"apodexis_symbols","arguments":{"name":"clamp","version":1}}
```
```json
{"name":"apodexis_read_symbol","arguments":{"name":"clamp","version":1,"symbol":"ceiling"}}
```
```json
{"name":"apodexis_impact","arguments":{"name":"clamp","version":1,"symbol":"ceiling"}}
```

The helper is used by `main`, which is used by `below`. The reports include
symbol names, not argument values. Static reachability does not imply a change
to the JSON interface. A preview compares the compiler's actual contracts.

Replace just the helper and add a boundary test in one batch:

```json
{"name":"apodexis_edit","arguments":{"name":"clamp","expected_version":1,"changes":[{"op":"replace","symbol":"ceiling","source":"F ceiling->i64\n  R 80\n"},{"op":"add","symbol":"above","source":"X above\n  A (= (main 101) 80)\n"}]}}
```

Copy `structuredContent.edit_id` into **both** following requests in the same
session. Inspect the preview before committing. It compiles the tool, runs all
declared tests under the normal denied policy, and returns a line-based change,
the candidate hash, test count and before/after contracts. No version is
published by either `edit` or `preview`.

```json
{"name":"apodexis_preview","arguments":{"name":"clamp","expected_version":1,"edit_id":"<edit_id>"}}
```
```json
{"name":"apodexis_commit_edit","arguments":{"name":"clamp","expected_version":1,"edit_id":"<edit_id>","mutation_id":"clamp-lower-limit"}}
```

A successful commit re-verifies the same bytes, retains the tool description,
and returns `tool.version` 2. Old versions remain callable. For input 90 the
original returns 90 and the edited version returns 80.

```json
{"name":"apodexis_invoke_saved","arguments":{"name":"clamp","version":2,"input":90,"limits":{"fuel":100000,"max_input_bytes":1024,"max_output_bytes":1024}}}
```

## Contracts and limits

- `symbols` lists `function`, `type` and `test` declarations in source order,
  including their direct dependencies. Optional `limit` is 1–16 (default 16).
  Pass `next_cursor` as `cursor` with the same version and limit until null.
  `read_symbol` also returns the original source from the header through the
  final code line, including its line ending. Coordinates are zero-based UTF-8
  bytes with an exclusive end; line numbers start at 1. Inter-declaration
  comments and blank lines are not owned by a declaration.
- `impact` includes the selected declaration, direct and transitive dependents
  and a flag for whether `main` is affected. `edit` reports the union for the
  old and candidate programs. These are static dependencies, not coverage data.
- Specify 1–32 changes against distinct original names. `add` and `replace`
  require `symbol` and `source` containing one complete matching declaration.
  Replacements keep their kind. Added declarations are appended in request
  order. `remove` takes only `symbol` in addition to `op`. `rename` takes
  `symbol` and `new_name` and rewrites checked call sites, constructors and
  type references, not comments, fields, local variables or quoted strings.
  For example: `{"op":"rename","symbol":"ceiling","new_name":"maximum"}`.
  New fragments must use final names. Names cannot swap in one batch. `main`
  may be replaced, but not renamed or removed. A dangling reference, duplicate
  symbol, second declaration, embedded NUL or unchanged candidate is refused.
- The checked graph supports 1,024 declarations and 16,384 reference sites
  per program. The existing 65,536-byte source and library response limits
  still apply. The server keeps eight distinct drafts in memory; the oldest
  is evicted first. No executable code is stored in a draft. `edit_id` binds
  name, expected version, exact original source and exact candidate, not
  authority. If a draft expires or the connection restarts, stage and preview
  again. `inspect` can still recover an old incompatible source for migration.
- On a compiler rejection inspect `error` and any `diagnostic` JSON text. For
  failing tests preview can include `failed_test`. Correct the changes and
  stage a new candidate. A passing preview requires at least one passing test
  and no failures; publication can still fail on quota, I/O or a concurrent
  edit. On `version_conflict`, inspect the new head before staging again.
- For a lost commit response, retry the **identical** request, including
  `mutation_id`, even after a server restart. The library checks the durable
  receipt before consulting drafts. Reusing an ID for different bytes or a
  different operation fails. Use `apodexis_diff` and `apodexis_rollback` as
  for any saved version. A rollback never grants permissions.

## Hermes

Use a stable, extracted native distribution and a separate private library.
Register its absolute `bin/apx-mcp` as a local stdio MCP server, passing
`--library` and the absolute library path as separate arguments. Restrict the
library to one trusted profile or workspace. Use Hermes tool discovery to find
`apodexis_search` and the six editing tools. Saved tool names are arguments,
not individually registered MCP methods. Do not register the build directory
or an unreviewed source checkout as the active executable.
