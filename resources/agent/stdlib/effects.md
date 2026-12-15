## effects

Host operations return err capability_denied in authoring MCP and source tests. No ambient access. See apodexis://guide/effects for CLI/serving distinctions.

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
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.
