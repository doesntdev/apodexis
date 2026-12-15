## stream

Pass carry, next UTF-8 chunk and final bool. First output item is next carry; remainder are complete records. Final flush emits a trailing fragment. LF/CRLF; CSV preserves quoted newlines. 1 MiB carry, 8 MiB combined, at most 100000 records.

```text
(stream_lines carry:str chunk:str final:bool) -> result [str] str
(stream_csv_records carry:str chunk:str final:bool) -> result [str] str  ; quote-aware CSV record framing preserving raw record text
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(stream_lines "" "abc" false) => (ok ["abc"])
```
