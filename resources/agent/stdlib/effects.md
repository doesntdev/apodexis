## effects

Streams: build --cli or --server (loopback TCP), [str] to i64. Otherwise cli_read returns err, writers 77. asset_read needs --server --asset-root. Other host calls need operator grants. Authoring MCP and source tests deny host access. See apodexis://guide/effects for CLI/serving distinctions.

```text
(fs_read relative_path:str) -> result str str  ; UTF-8 file read under explicit read root. Denied in authoring MCP
(fs_write relative_path:str contents:str) -> result i64 str  ; atomic write under explicit write root. Denied in authoring MCP
(env_get name:str) -> result str str  ; operator-allowlisted environment name. Denied in authoring MCP
(clock_ms) -> result i64 str
(random_hex bytes:i64) -> result str str
(http_get exact_url:str) -> result str str
(http_request strict_request_json:str) -> result str str
(pqc_seal strict_request_json:str) -> result str str
(pqc_open strict_request_json:str) -> result str str
(sqlite_query str) -> result str str
(fs_read_chunk str) -> result str str
(cli_read count:i64) -> result [i64] str  ; CLI input, EOF is empty Denied in authoring MCP
(cli_write [i64]) -> i64  ; CLI output, returns 0 on success Denied in authoring MCP
(cli_print str) -> i64  ; CLI text stdout, returns 0 on success Denied in authoring MCP
(cli_error str) -> i64  ; CLI text stderr, returns 0 on success Denied in authoring MCP
(asset_read str) -> result [i64] str
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

cli_read: See apodexis://stdlib/binary for bytes_to_text, bytes_slice.

fs_read_chunk: See apodexis://stdlib/stream for stream_lines, stream_csv_records.

cli_write: See apodexis://stdlib/binary for text_to_bytes, bytes_join.
