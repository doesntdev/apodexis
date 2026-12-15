# Binary group (170–189)

All byte-array arguments use `[i64]`; every consumed element is checked to be an integer in the inclusive range 0–255. Packed and ordinary boxed integer arrays are both supported. Failures documented as `result` values return `err str`; wrong statically typed inputs still follow the runtime's usual type-check/trap path. Work is fuel-charged proportionally to bytes or scan work. Allocation/output remain bounded by runtime memory limits.

| Opcode | Builtin | Signature | Behavior |
|---:|---|---|---|
| 170 | `bytes_check` | `[i64] -> result [i64] str` | Return the same immutable array in `ok` if all values are bytes; otherwise `err "byte out of range"`. |
| 171 | `bytes_length` | `[i64] -> result i64 str` | Checked byte count. |
| 172 | `bytes_concat` | `[i64] [i64] -> result [i64] str` | Concatenate without interpreting text. |
| 173 | `bytes_slice` | `[i64] i64 i64 -> result [i64] str` | Zero-based `(start,count)`; negative or out-of-range slice returns `err "byte slice out of bounds"`. |
| 174 | `text_to_bytes` | `str -> [i64]` | Copy the UTF-8 byte representation of text (including embedded NUL). |
| 175 | `bytes_to_text` | `[i64] -> result str str` | Require valid UTF-8; NUL is valid. Invalid sequences return `err "invalid UTF-8 bytes"`. |
| 176 | `base64_encode` | `[i64] -> result str str` | RFC 4648 standard alphabet, required `=` padding. |
| 177 | `base64_decode` | `str -> result [i64] str` | Accept only canonical standard Base64: length multiple of four, correct final padding, no whitespace/alternate alphabet, and zero unused pad bits. |
| 178 | `hex_encode` | `[i64] -> result str str` | Lowercase hexadecimal, two digits per byte. |
| 179 | `hex_decode` | `str -> result [i64] str` | Accept only even-length lowercase `[0-9a-f]` text; uppercase is rejected as noncanonical. |
| 180 | `sha256` | `[i64] -> str` | Lowercase 64-character SHA-256 digest over raw bytes, including arbitrary non-UTF-8 bytes. |
| 181 | `sha256_text` | `str -> str` | SHA-256 digest over the string's UTF-8 bytes. |
| 182 | `sha256_join` | `[i64] [i64] -> str` | SHA-256 of `left_bytes || right_bytes` exactly: raw concatenation, with no delimiter, length prefix, terminator, or text conversion. |
| 183 | `bytes_equal` | `[i64] [i64] -> result bool str` | Exact bytewise equality. |
| 184 | `bytes_compare` | `[i64] [i64] -> result i64 str` | Unsigned lexicographic compare: `-1`, `0`, or `1`. |
| 185 | `bytes_find` | `[i64] [i64] -> result i64 str` | First matching byte offset; `-1` when absent; empty needle matches at zero. |
| 186 | `bytes_reverse` | `[i64] -> result [i64] str` | Reverse byte order. |
| 187 | `bytes_repeat` | `[i64] i64 -> result [i64] str` | Repeat zero or more times; negative counts return `err "invalid repeat count"`. |
| 188 | `bytes_xor` | `[i64] [i64] -> result [i64] str` | Elementwise XOR; lengths must match or return `err "byte xor length mismatch"`. |
| 189 | `bytes_pad` | `[i64] i64 i64 -> result [i64] str` | Right-pad to target length with a 0–255 value; never truncates. |

Encoding/decoding errors are `"invalid canonical base64"` and `"invalid canonical hex"`. Byte input validation uses `"byte out of range"`. Hashing invalid bytes traps; use `bytes_check` first to get an error value instead.

## SHA-256 verification and dependency

The compiler and native worker use the same SHA-256 implementation. `examples/stdlib/binary.apx` encodes a byte array as Base64. Its tests cover canonical rejection, UTF-8 with NUL, invalid byte boundaries and SHA-256 known vectors. A digest checks byte identity, not provenance or authenticity.
