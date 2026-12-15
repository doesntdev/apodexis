## csv

Rows must be rectangular. Comma delimiter; doubled quotes, quoted multiline cells, LF/CRLF. csv_encode emits LF without trailing newline. Typed rows: pass a flat struct name, not a string. First row must name all fields once, any order. Cells: str, i64, f64, bool (true/false); no trimming. Check err before using output.

```text
(table_decode Row [[str]]) -> result [Row] str
(csv_decode Row str) -> result [Row] str  ; strict rectangular CSV, checked header mapping and scalar columns
(csv_parse str) -> result [[str]] str  ; strict rectangular CSV with RFC-style quoted fields
(csv_encode [[str]]) -> result str str  ; deterministic CSV encoding
(csv_select [[str]] headers:[str]) -> result [[str]] str  ; select unique header columns
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(table_decode Sale rows)
(csv_decode Sale text)
```
