## binary

Bytes 0..255. Padded Base64 with zero spare bits. hex_decode needs lowercase. Pack floats as arrays. JSON fragments must be valid or trap. Pack/unpack le/be: i32/i64, u16/u32, finite IEEE f32/f64. Out-of-range fields trap. Hex has even length. Hashing invalid bytes traps. sha256_join hashes raw concatenation. NUL is valid UTF-8.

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
(pack_u16_le i64) -> [i64]  ; u16 le serialization
(unpack_u16_le [i64] offset:i64) -> i64  ; u16 le read
(pack_u32_le i64) -> [i64]  ; u32 le serialization
(unpack_u32_le [i64] offset:i64) -> i64  ; u32 le read
(pack_i32_le i64) -> [i64]  ; i32 le serialization
(unpack_i32_le [i64] offset:i64) -> i64  ; i32 le read
(pack_i64_le i64) -> [i64]  ; i64 le serialization
(unpack_i64_le [i64] offset:i64) -> i64  ; i64 le read
(pack_f32_le [f64]) -> [i64]  ; f32 le serialization
(unpack_f32_le [i64] offset:i64) -> f64  ; f32 le read
(pack_f64_le [f64]) -> [i64]  ; f64 le serialization
(unpack_f64_le [i64] offset:i64) -> f64  ; f64 le read
(pack_u16_be i64) -> [i64]  ; u16 be serialization
(unpack_u16_be [i64] offset:i64) -> i64  ; u16 be read
(pack_u32_be i64) -> [i64]  ; u32 be serialization
(unpack_u32_be [i64] offset:i64) -> i64  ; u32 be read
(pack_i32_be i64) -> [i64]  ; i32 be serialization
(unpack_i32_be [i64] offset:i64) -> i64  ; i32 be read
(pack_i64_be i64) -> [i64]  ; i64 be serialization
(unpack_i64_be [i64] offset:i64) -> i64  ; i64 be read
(pack_f32_be [f64]) -> [i64]  ; f32 be serialization
(unpack_f32_be [i64] offset:i64) -> f64  ; f32 be read
(pack_f64_be [f64]) -> [i64]  ; f64 be serialization
(unpack_f64_be [i64] offset:i64) -> f64  ; f64 be read
(bytes_join [[i64]]) -> [i64]  ; validate and concatenate byte arrays
(json_members str) -> map str  ; map field names to encoded JSON values
(json_elements str) -> [str]  ; array of encoded JSON values
(json_object map str) -> str  ; assemble validated JSON members
(json_array [str]) -> str  ; assemble validated JSON array
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(base64_decode "YQ==") => (ok [97])
```

json_members: See apodexis://stdlib/text for str_starts_with, str_split.

bytes_to_text: See apodexis://stdlib/stream for stream_lines, stream_csv_records.
