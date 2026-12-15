# Apodexis data standard library

There are 287 built-ins. Short call names and compact loops are frontend
spellings, not additional opcodes. See [text aliases](text.md#short-call-names)
and [array transformations](collections.md). Use `apodexis_lookup` for a
specific signature and `apodexis_find` for a task description.

These are native language operations, not new MCP methods. Discover them via `apodexis://spec/stdlib` and `apodexis://spec/opcodes`. All the examples under `examples/stdlib/` have a `main` entrypoint and embedded `X` tests. From a built checkout or an extracted distribution:

```sh
bin/apodexis test examples/stdlib/typed_csv.apx --json
```

`typed_csv.apx` takes CSV **text** as its JSON input, not a file path. It converts a header and cells into checked records, selects active entries and sorts them by units. The `main` body is:

```apodexis
F main text:str->result [Sale] str
  C (csv_decode Sale text)
    ok rows
      R (ok (sort_by (filter rows active) units))
    err problem
      R (err problem)
```

| Task | Guide | Program under `examples/stdlib/` |
|---|---|---|
| Filter, rank, group and reconcile records | [Collections](collections.md) | `collections.apx`, `rowdiff_indexed.apx` |
| Parse, project and serialize data | [CSV](csv.md), [tables](data.md) | `csv.apx`, `table.apx`, `typed_csv.apx` |
| Normalize a timestamp to UTC | [Dates](dates.md) | `dates.apx` |
| Match patterns and format strings | [Text](text.md) | `text.apx` |
| Total decimal amounts and compute statistics | [Math](math.md) | `math.apx` |
| Transform byte arrays and hash content | [Binary](binary.md) | `binary.apx` |
| Parse a data subset or query JSON | [XML, YAML and JSON Pointer](formats.md) | `formats.apx` |
| Run an operator-approved statement | [Optional SQLite](sqlite.md) | `sqlite.apx` |
| Compress, list and decode in memory | [Archives](archive.md) | `archive.apx` |
| Frame split records and count a large file | [Streaming](stream.md), [chunk grants](data.md) | `stream.apx`, `read_chunks.apx`, `stream_count.apx` |

Only `fs_read_chunk` and `sqlite_query` in this extension require host access. They return `err capability_denied` in ordinary authoring, verification and saved-tool calls. A data-only v4 policy is exclusive to CLI `run --capabilities`; it does not grant shell access or change other policy versions. Parsing and transformation require no file permissions.

## Maintainer checks

`make test-stdlib` exercises the native programs. `make test-data` adds optional Python standard-library cross-checks, server restarts and incremental file processing. `make test-sqlite` uses a disposable local database. Use `python3 -B tools/sync_stdlib.py --write` after editing opcode definitions, then run it without `--write` to check the committed static resources. Neither building nor using the default compiler requires the generator or Python.
