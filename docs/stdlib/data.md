# Typed tables and explicit data capabilities

`(table_decode Row cells)` converts an array of string arrays to `result [Row] str`.
The first row must name every declared field once, in any order. Rows may have
1–256 `str`, `i64`, `f64` or `bool` fields. Empty input or an incorrect header
returns `csv_header`; a mismatched row width returns `csv_width`. Strings are
not trimmed. Numbers use checked `parse_i64` and `parse_f64`; booleans are
exactly `true` or `false`. Failures are `csv_i64`, `csv_f64` or `csv_bool`.
There is no partial success. See `examples/stdlib/table.apx` for a typed schema
and tests. This transformation requires no file permission.

## Reading a UTF-8 file incrementally

The operator may select a **dedicated** directory with a v4 CLI-only policy.
This is not a permission to access any unrelated data: keep credentials,
configuration, databases and private files out of the granted tree.

```json
{"schema":"apodexis.host_policy.v4","chunk_root":"/absolute/data/directory","max_bytes":65536,"max_requests":4}
```

Pass this policy to `bin/apodexis run examples/stdlib/read_chunks.apx` using
`--capabilities policy.json --input request.json --json`. For `request.json`:

```json
{"path":"data.txt","offset":0,"bytes":65536}
```

`(fs_read_chunk (json_encode request))` returns `result str str`. The byte
offset starts at zero. Advance by `(# chunk)` **not** the requested size;
a page ends before a split UTF-8 scalar. Nonempty input that cannot fit its
first scalar returns an error, not a false EOF. Use pages of at least four
bytes. A successful empty string means EOF; an offset past EOF is invalid.
The directory is pinned, paths are relative, and symlinks, hardlinked files,
non-regular files and traversal are rejected. `max_bytes` caps **each** request
(up to 1 MiB), and `max_requests` caps one invocation (up to 1,024, default 64).
The caller must keep the input stable: this is not a filesystem snapshot.
A single invocation can now release [temporary page data](stream.md#iteration-lifetimes)
in eligible loops. A read never resets the worker or its request and fuel counters.
Use separate invocations when the file exceeds those budgets or the program must
retain more state than fits. Saving a tool grants no external operation.

## Policy separation

The v4 policy accepts exactly one of `chunk_root` or `sqlite`, plus `schema`
and optional `max_bytes` and `max_requests`. It cannot include legacy grants,
HTTP credentials or private keys. `read_root` alone does not authorize chunk
reads; the chunk grant does not enable whole-file `fs_read`. The standard
binary refuses a database grant. Manifest serving rejects v4 and authoring
MCP execution remains ungranted. No online service or database is provisioned.
