## stream

UTF-8 LF/CRLF: item 0 is next carry, then complete records. Flush final=true. CSV keeps quoted newlines. 1 MiB carry, 8 MiB combined, at most 100000 records.

```text
(stream_lines carry:str chunk:str final:bool) -> result [str] str
(stream_csv_records carry:str chunk:str final:bool) -> result [str] str  ; quote-aware CSV record framing preserving raw record text
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(stream_lines "" "abc" false) => (ok ["abc"])
```

stream_lines: See apodexis://stdlib/text for str_normalize, str_split.

stream_csv_records: See apodexis://stdlib/csv for csv_parse, csv_decode.
