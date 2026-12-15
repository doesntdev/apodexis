# Text operations and pattern matching

All operations are pure, locale-independent and use explicit Apodexis string lengths (embedded NUL bytes are preserved). String offsets in this group are UTF-8 byte offsets where applicable; `str_count` and `str_reverse` work in Unicode scalar values. No operation uses `regex.h`, locale APIs or external dependencies.

## Short call names

`trim`, `split`, `join`, `repeat`, `normalize`, `replace`, `starts_with` and
`ends_with` stand for the matching `str_` operation. `lower` and `upper` map
to `str_lower_ascii` and `str_upper_ascii`, not Unicode case folding.
A local declaration with that short name wins. `find`, `slice` and `format`
are not automatic aliases. Exact MCP lookup returns the canonical signature.

## Regex subset

`regex_match(pattern, text) -> result bool str` requires a match of the entire input. `regex_search(pattern, text) -> result i64 str` returns the UTF-8 byte offset of the earliest matching start, or `-1` when no match exists. Both report invalid patterns as `err` strings. Patterns are limited to 256 scalar tokens and support:

- `^` at the beginning and `$` at the end;
- literal Unicode scalars and backslash escaping of a metacharacter;
- `.` for any scalar except line feed;
- ASCII bracket classes and ranges, e.g. `[A-Za-z0-9]` and `[^ ]`;
- postfix `?`, `*`, and `+` (zero/one, zero-or-more, one-or-more).

Unsupported operators such as alternation, grouping and counted repetition, misplaced anchors, and nonliteral escapes such as `\d` or `\1` return `err`. Use `[0-9]` for ASCII digits and escape literal metacharacters with a backslash. Character classes are ASCII-only. The matcher uses position-state dynamic programming, not backtracking: at most 256 token passes over the input scalar positions, with fuel charged once per token and input position. Invalid UTF-8 input/patterns produce an `err`; resource and fuel traps are not caught. Empty pattern matches the whole empty string and searches at byte offset zero.

## APIs

| Opcode | Operation | Behavior |
|---|---|---|
| 120 | `regex_match(pattern,text)` | `result bool str`, whole-string match |
| 121 | `regex_search(pattern,text)` | `result i64 str`, earliest byte offset or `-1` |
| 122 | `str_format(template,[str])` | Sequential `{}` substitutions; `{{` and `}}` emit literal braces; returns `result str str` on argument-count/type errors |
| 123 | `str_normalize(text)` | Lowercases ASCII A–Z, collapses ASCII whitespace (`SP HT LF CR FF VT`) to one space and trims ends |
| 124 | `str_join([str],separator)` | Joins strings; empty input returns empty string |
| 125–127 | `str_starts_with`, `str_ends_with`, `str_contains` | Byte-exact checks; empty needle/prefix/suffix succeeds |
| 128 | `str_repeat(text,count)` | Repeats exact bytes; count must be nonnegative |
| 129–130 | `str_pad_left`, `str_pad_right` | Pads to a minimum UTF-8 byte width with ASCII spaces; never truncates |
| 131 | `str_reverse(text)` | Reverses Unicode scalar values, preserving each scalar's UTF-8 encoding |
| 132 | `str_count(text)` | Counts valid UTF-8 Unicode scalar values |
| 133–134 | `str_replace_first`, `str_replace_all` | Replaces non-overlapping byte-exact matches; empty needle is an error |
| 135 | `str_slug_ascii(text)` | ASCII lowercase alphanumerics, with runs of other bytes becoming single dashes between words; non-ASCII bytes are separators |
| 136 | `str_is_ascii(text)` | True iff every byte is below 0x80 |
| 137–138 | `str_hex_encode`, `str_hex_decode` | Lowercase byte hex encoding; decode accepts either hex case and returns `result str str` |


Formatting takes only `[str]` arguments, so callers explicitly convert non-string values (for example, with `str_i64`). `str_hex_decode` errors on odd length, non-hex input, or decoded bytes that are not valid UTF-8. Invalid argument types, negative repeat/pad widths, empty replacement needles and size-limit violations return ordinary error variants where the opcode has a result type, otherwise the standard runtime/type trap applies. Every allocated output is bounded by the runtime's arena/memory limits.

## Example

`text.apx` includes `main`, valid/invalid regex examples and source-level tests for the whole API. Expected main result:

```text
hello world: alpha, beta
```

Other expected values include regex search of `[0-9]+` in `item42` → `ok 4`, `str_reverse "aé😀"` → `😀éa`, and `str_hex_encode "ok"` → `6f6b`. A reversed range such as `[z-a]` returns `err "invalid character class range"`.

Run `bin/apodexis test examples/stdlib/text.apx --json` from the checkout or extracted bundle.
