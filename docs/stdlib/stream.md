# Stream framing

Two bounded, pure operations turn arbitrary text chunks into line or CSV-record
frames. Both accept `(carry, chunk, final)` and return `result [str] str`.
On `ok`, element **0 is the next carry**, and elements 1 onward are complete
records. On `err`, the payload explains a framing/input problem. Pass the returned
carry to the next call; do not append it to emitted records.

## `stream_lines(carry:str, chunk:str, final:bool)`

Frames UTF-8 text at LF. A CR immediately before LF is removed as the CRLF
terminator; other CR bytes remain record content. Empty records between adjacent
newlines are preserved. A trailing LF does not manufacture another empty record.
A non-final trailing fragment is returned as carry. With `final=true`, a
non-empty trailing fragment is emitted as the last line and carry is empty.

Example: `stream_lines("", "one\r\ntw", false)` returns
`ok ["tw", "one"]`; then `stream_lines("tw", "o\nlast", true)` returns
`ok ["", "two", "last"]`.

## `stream_csv_records(carry:str, chunk:str, final:bool)`

Frames at LF outside a quoted CSV field. CRLF outside quotes is treated as the
record terminator; CRLF inside quotes is retained byte-for-byte in the raw
record. Doubled quotes inside quoted fields are escapes. This operation frames
and retains raw record contents; it does not parse or normalize fields, so pass
complete emitted records to `csv_parse`.

A final open quoted field or invalid quote placement returns an error. Non-final
incomplete records remain carry, including a quoted record spanning chunks.

## Limits and errors

- Carry is limited to 1 MiB; combined carry plus chunk work is limited to 8 MiB,
  and each call emits at most 100,000 records.
- Inputs must be valid UTF-8. Invalid UTF-8, invalid CSV quoting, an unterminated
  final CSV quote, or exceeding a bound returns `err`.
- Work is fuel-charged proportional to bytes scanned. Runtime allocation/fuel
  traps remain normal runtime traps.
- No host operations or external state are used.

`examples/stdlib/stream.apx` covers split records and final flushes. For a
file larger than one worker's input budget, `examples/stdlib/stream_count.apx`
returns a cursor with the next offset, carry, total count and EOF flag. It
reads only one [operator-granted page](data.md) per invocation. The optional
`tests/test_streaming.py` exercises the full workflow with a disposable file.

## Iteration lifetimes

A `W` or `E` loop using these operations, `fs_read_chunk`, or CLI I/O (even
through a helper) can release intermediate data at the end of each iteration.
Keep only the tail and counters when possible. The iterable itself, earlier
snapshots and the final result remain valid. A read or write is not a reset.

The optimization covers scalar state, strings, `[i64]`, `[str]` and their
`option`/`result` wrappers. Loops touching an older builder, carrying other
boxed shapes such as maps or records, or updating more than 16 boxed outer
bindings use ordinary execution-lifetime storage. This is an optimization
threshold, not a language restriction. Keeping a growing array or string still
costs memory and copying time. Peak space must fit the current work and the
live values being preserved. Fuel and host limits still span the invocation.
