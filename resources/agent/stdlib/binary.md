## binary

Bytes = [i64], each 0..255. Base64 is canonical standard padded, including zero spare bits. Hex is even-length lowercase. Invalid bytes trap in hashing; validate first. sha256_join hashes raw concatenation. NUL is valid UTF-8.

```text
(bytes_check [i64]) -> result [i64] str  ; validate every byte is in 0..255
(bytes_length [i64]) -> result i64 str  ; checked byte count
(bytes_concat [i64] [i64]) -> result [i64] str  ; concatenate bytes
(bytes_slice [i64] start:i64 count:i64) -> result [i64] str  ; checked zero-based slice
(text_to_bytes str) -> [i64]  ; UTF-8 encode text
(bytes_to_text [i64]) -> result str str  ; require valid UTF-8
(base64_encode [i64]) -> result str str  ; canonical padded RFC 4648 standard alphabet
(base64_decode str) -> result [i64] str  ; require canonical padded RFC 4648 spelling
(hex_encode [i64]) -> result str str  ; lowercase hexadecimal
(hex_decode str) -> result [i64] str  ; require even-length lowercase hexadecimal
(sha256 [i64]) -> str  ; lowercase SHA-256 digest of raw bytes
(sha256_text str) -> str  ; lowercase SHA-256 digest of UTF-8 bytes
(sha256_join [i64] [i64]) -> str  ; digest of raw left bytes followed by raw right bytes
(bytes_equal [i64] [i64]) -> result bool str  ; bytewise equality
(bytes_compare [i64] [i64]) -> result i64 str  ; unsigned lexicographic order -1/0/1
(bytes_find [i64] needle:[i64]) -> result i64 str  ; first offset or -1
(bytes_reverse [i64]) -> result [i64] str  ; reverse byte order
(bytes_repeat [i64] count:i64) -> result [i64] str  ; repeat zero or more times
(bytes_xor [i64] [i64]) -> result [i64] str  ; XOR equal-length byte arrays
(bytes_pad [i64] target:i64 pad_byte:i64) -> result [i64] str  ; right-pad without truncation
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(base64_decode "YQ==") => (ok [97])
```
