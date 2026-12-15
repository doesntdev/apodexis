# CSV and typed records

`(csv_decode Row text)` parses the table and applies the checked column mapping
described in [typed tables](data.md). It returns `result [Row] str`. The
`examples/stdlib/typed_csv.apx` application filters active sales and sorts by
units, preserving CSV quoted content and accepting reordered headers.

These functions are pure and return ordinary `result` values for CSV-level
input problems. Operand type errors and runtime resource/fuel traps remain
terminal. Strings are byte-length-aware UTF-8; malformed UTF-8 is rejected while
parsing. The implementation accepts inputs up to 8 MiB and tables up to 200,000
cells/rows. Runtime allocation and output quotas also apply.

## `csv_parse(text) -> result [[str]] str` (opcode 80)

Parses strict comma-separated records into rows of string cells. A quote is only
valid at the start of a field; fields may be quoted, and `""` inside a quoted
field decodes to one quote. Commas and LF/CRLF newlines are permitted inside
quotes. Outside quotes, records end on LF or CRLF; bare CR is invalid. Bytes
(including whitespace) after a closing quote are invalid. All rows must have
identical widths. Empty input is an empty table; a final record terminator does
not make a phantom row; an empty physical record is a single empty cell.

The parser preserves the exact LF or CRLF sequence inside quoted cells. This is
not a streaming parser. CSV grammar/rectangularity failures return `err` with a
stable descriptive string, e.g. `"bytes after closing quote"` or
`"CSV rows are not rectangular"`.

## `csv_encode(rows) -> result str str` (opcode 81)

Encodes rectangular `[[str]]`. It quotes fields containing comma, quote, CR or
LF and doubles quotes inside quoted fields. Record separators are always LF;
cell contents (including embedded newlines) are unchanged. Fields with no such
characters are emitted unquoted except for a single empty cell, encoded as
two quotes. An empty table encodes as empty text. Zero-column rows, bare CR
and nonrectangular input return an error result.
This canonical form is deterministic; parsing its output reproduces the same
cell values (including CRLF embedded in quoted fields).

## `csv_select(rows, headers) -> result [[str]] str` (opcode 82)

`rows` includes a header row. The function returns that header row projected to
`headers`, followed by each data row projected in the same requested order.
Header matching is exact byte equality (case-sensitive UTF-8). Every header in
the source header row must be unique, and requested names must be unique and
present. Missing/duplicate names and ragged input return `err`. An empty table
has no header and is an error; an empty requested list yields rows with zero
columns.

## Examples

`csv.apx` includes a deterministic parse → encode → parse equality test and a
practical table example selecting `name` and `score` from a CSV whose `note`
column contains a comma or embedded newline. The practical example returns:

```text
name,score
Ada,10
Lin,12
```

The source tests also check ragged-row and malformed-quote errors. For records
that span input chunks see [incremental framing](stream.md).
