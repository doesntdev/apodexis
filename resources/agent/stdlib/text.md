## text

str_char, str_slice, str_find use Unicode scalar positions; # and padding use UTF-8 bytes. regex_search: byte offset or -1. ASCII case/space. Empty split delimiters trap. Regex supports ^ $ . ASCII classes/ranges and ? * +, no alternation or groups. Match covers all input. str_format substitutes {} and escapes {{ }}. Empty replacement needles trap.

```text
(str_chars str) -> i64  ; Unicode scalar count
(str_char str i64) -> option str  ; Unicode scalar index, none when out of bounds
(str_slice str start:i64 count:i64) -> str  ; Unicode scalar slice, checked bounds
(str_find str str) -> option i64  ; first match in scalar units, empty needle matches zero
(str_split str delimiter:str) -> [str]  ; preserve empty segments
(str_trim str) -> str  ; trim ASCII whitespace
(str_replace str needle:str replacement:str) -> str  ; all non-overlapping matches
(str_lower_ascii str) -> str  ; ASCII lowercase only
(str_upper_ascii str) -> str  ; ASCII uppercase only
(parse_i64 str) -> result i64 str  ; strict complete signed decimal with checked range
(parse_f64 str) -> result f64 str  ; strict complete finite decimal/exponent, finite underflow accepted
(str_i64 i64) -> str  ; decimal formatting
(str_f64 f64) -> str  ; finite round-trip formatting
(regex_match pattern:str str) -> result bool str  ; deterministic regular subset, full-string match
(regex_search pattern:str str) -> result i64 str  ; byte offset of first match or -1
(str_format str [str]) -> result str str  ; sequential {} placeholders, {{ and }} escapes
(str_normalize str) -> str  ; ASCII lowercase and collapse/trim ASCII whitespace
(str_join [str] separator:str) -> str
(str_starts_with str str) -> bool
(str_ends_with str str) -> bool
(str_contains str needle:str) -> bool  ; empty needle is present
(str_repeat str count:i64) -> str  ; count must be nonnegative
(str_pad_left str width:i64) -> str  ; pads with ASCII spaces
(str_pad_right str width:i64) -> str  ; pads with ASCII spaces
(str_reverse str) -> str  ; reverses Unicode scalar values
(str_count str) -> i64  ; Unicode scalar count
(str_replace_first str needle:str replacement:str) -> str  ; first non-overlapping byte match
(str_replace_all str needle:str replacement:str) -> str  ; all non-overlapping matches
(str_slug_ascii str) -> str  ; lowercase ASCII alphanumerics separated by single dashes
(str_is_ascii str) -> bool
(str_hex_encode str) -> str  ; lowercase hex of UTF-8 bytes
(str_hex_decode str) -> result str str  ; accepts either hex case
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(str_normalize " A  B ") => "a b"
(str_join ["a" "b"] ",") => "a,b"
```

str_starts_with, str_split: See apodexis://stdlib/formats for json_pointer, json_pointer_get.
