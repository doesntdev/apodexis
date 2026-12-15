# SQLite: optional read-only CLI profile

`make sqlite` builds `bin/apodexis-sqlite` alongside the ordinary CLI. This profile requires SQLite development headers and a system library supporting `SQLITE_OPEN_NOFOLLOW`, defensive mode and trusted-schema controls. The default build, native worker and ordinary MCP server retain their libc-only dependency boundary. `make dist-sqlite` packages both CLIs; the additional CLI requires the SQLite shared library on its destination.

## Use a named query

Use a trusted existing database owned by the operator or root, with a single link, no symlinks and no group/world write access. Keep it in an operator-controlled directory. Copy `examples/stdlib/sqlite-policy.json` to a private policy file outside the checkout, set `sqlite.path` to the absolute database path, and select only the statements this program needs. The sample expects `sample(id INTEGER PRIMARY KEY, label TEXT)`. Its `by_id` query is fixed by the operator, not supplied by the program.

The input for `examples/stdlib/sqlite.apx` is a string containing a JSON document. For example, use this JSON value in `request.json`:

```json
"{\"query\":\"by_id\",\"params\":{\"id\":1}}"
```

```sh
bin/apodexis-sqlite run examples/stdlib/sqlite.apx --capabilities policy.json --input request.json --json
```

A successful `(sqlite_query request)` returns `ok` with JSON text containing an array of rows. For a missing ID it returns `ok` with `[]`. Decode into the expected application type with `json_decode`. Check the `result` tag separately from the outer execution status.

## Limits

- Use a CLI-only `apodexis.host_policy.v4` object containing `sqlite`, optional `max_bytes` and `max_requests`. It cannot grant chunk reads or legacy permissions simultaneously. Source tests, saved tools, ordinary authoring MCP and manifest serving have no SQL access.
- A policy may bind 32 statements, with 16 named `:parameters` per query. Each parameter is declared as `int` or `text` (at most 1,024 bytes). SQL and database paths in caller input are rejected. The broker enforces single read-only statements with bound parameters. There are no write or schema-management operations.
- Limits: 4,096 SQL bytes, 64 result columns, 500 rows per query, 256 KiB maximum result text, and the operator and execution budgets. Use distinct simple column names. Blob results are not supported. Queries exceeding limits fail rather than silently returning a partial result.
- The database, query definitions and SQLite runtime are trusted. Read-only queries can still disclose whatever data the approved statements select. Results are host observations, not deterministic snapshots of a changing database.

`make test-sqlite` exercises the optional CLI on an isolated fixture, including refusal of caller-supplied SQL, bad types and writes, and verifies the original database bytes did not change.
