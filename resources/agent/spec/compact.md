# Apodexis · writing a tool

Use this page first. `apodexis://spec/index` routes to short topics; `apodexis_lookup` takes an exact builtin `name`, `apodexis_find` a goal `query`. Read `apodexis://spec/compact` instead if you need the entire signature list at once. Full references: `apodexis://spec/language`, `apodexis://spec/types`, `apodexis://spec/stdlib`.

## Source

UTF-8. First line `M module_name`. Top level at column zero. Indent each block exactly two more spaces. One statement including its whole expression per physical line. Blank lines allowed; `;` starts a comment outside strings. Use simple ASCII identifiers. No commas between arguments, block colons, implicit returns, methods, infix expressions, else, break or continue.

```text
T Name struct              fields below: one field:Type per line
F name x:T y:U->V          typed parameters and return; zero args: F name->V
X test_name                test block; assert with A
L x expr                   bind a new local (no shadowing an active name)
L x:T expr                 explicit local type; needed if ambiguous
S x expr                   rebind existing local, same type
P b expr                   append; exactly S b (push b expr)
R expr                     return immediately
? boolExpr                 if true execute indented block
W boolExpr                 while; update the condition inside
E item arrayExpr           iterate values, in order
C variantExpr              exhaustive match; indent arms, then bodies
A boolExpr                 assert or trap
Z "message"                trap; never an err value
```

Call `(function arg1 arg2)` or `(function)`; functions take positional arguments. A call needs a statement, e.g. `L y (f x)`. Construct `(Point x=3 y=4)` with all named fields once. Read `p.x`, `rows[i]`, `rows[(+ i 1)].x` with no space before the suffix. Canonical forms `(. p x)` and `(@ rows i)` mean the same. Arrays `[1 -2 3]`, strings `"text"` with `\n \r \t \0 \\ \" \u{E9}` escapes. `_` asks for a typed-hole diagnostic, not runnable code.

## Values

- `i64`, finite `f64`, `bool` (`true false`), `str`, `[T]`, `map T` (string keys), named structs, `option T`, `result T E`. Letters T/U/V/E in signatures stand for concrete types. No implicit casts, null type, tuples, closures or general user-enum construction. For ambiguous values use `L xs:[i64] []` or `L v:option str (none)`.
- Use `(some x)` / `(none)` or `(ok x)` / `(err e)` with an expected type. Match both arms with `C`: `some x` and `none`, or `ok x` and `err e`. An error value does not return automatically. Keep return types consistent on every path.
- All updates produce values. `L b (buf T capacity)` fixes the item type and capacity. `P b x` retains the append; `(count b)` is used length, `(cap b)` capacity, `(finish b)` returns `[T]`. Builders are local only. Old aliases never change. Update records with `(with p x=3)`.
- `(+ a b)` etc.: `+ - * / %` binary, same numeric type; `%` integers only, integer division truncates toward zero. Compare `= !=` structurally except builders; `< <= > >=` numeric only. `(! b)` negates. `(& a b)` and `(| a b)` evaluate **both** sides: guard an index with `?`, not `&`.
- `(# xs)` array length or UTF-8 byte length. Index from 0. `(array_get xs i)` returns an option. `(cat a b)` joins two strings. `(str_i64 n)` formats; `(parse_i64 s)` returns `result i64 str`. `(map T)` creates a map; `(map_get m key)` returns an option, `S m (map_put m key value)` writes back. Keys enumerate in UTF-8 byte order.
- `main` takes zero arguments (JSON null) or one JSON input. Arrays and scalars map directly; maps and structs are objects. Exact struct fields; no missing/extra fields, numeric strings or boolean-to-integer coercion. Direct option/result inputs unsupported; tagged values are accepted in typed map payloads. Outputs: `{"tag":"ok","value":...}`, `{"tag":"err","error":...}`, `{"tag":"some","value":...}`, `{"tag":"none"}`. Don't wrap plain output unless requested.

## Two complete modules (use separately)

```apodexis
M offsets
T Point struct
  x:i64
  y:i64
F main rows:[Point]->[i64]
  L out (buf i64 (# rows))
  E p rows
    ? (> p.x 0)
      P out (- p.x p.y)
  R (finish out)
X sample
  A (= (main [(Point x=1 y=4)]) [-3])
```

```apodexis
M reader
F main s:str->i64
  C (parse_i64 s)
    ok n
      R n
    err reason
      R 0
X invalid
  A (= (main "bad") 0)
```

## Validate

`apodexis_verify` takes complete source: check status, diagnostics and actual passing X tests. It does not run representative `main` inputs. Use `apodexis_run` with source, input and `limits` such as `{"fuel":100000,"max_input_bytes":65536,"max_output_bytes":65536}`. Check execution status **and** application output. Preserve exact source on handoff. For repeated calls compile once, invoke with `artifact_id`, input and limits, release in the same session.

MCP authoring and tests have **no host grants**. Host calls return `err "capability_denied"`. Overflow, divide by zero, bad indexes, capacity, fuel, depth, memory and I/O bounds can terminate execution; no catch. Check the exact operation before assuming a result type.

## Builtins

Notation: `(name positional_types) -> return_type`; labels like `scale:i64` describe positions, not named arguments. T, U, N and Row are placeholders. Existing functions take precedence over extension names.

## basic

N means matching i64 or f64, T/U are placeholders. Operators are prefix. Both boolean operands run. Checked indexing and builder capacity trap.

```text
(+ N N) -> N
(- N N) -> N
(* N N) -> N
(/ N N) -> N
(% i64 i64) -> i64
(= T T) -> bool
(!= T T) -> bool
(< N N) -> bool
(<= N N) -> bool
(> N N) -> bool
(>= N N) -> bool
(! bool) -> bool
(& bool bool) -> bool
(| bool bool) -> bool
(cat str str) -> str
(# array_or_str) -> i64
(@ [T] i64) -> T
(. Row field) -> field_type
(buf T capacity:i64) -> builder T
(push builder T T) -> builder T
(finish builder T) -> [T]
(count builder T) -> i64
(cap builder T) -> i64
(i64 N) -> i64
(f64 N) -> f64
(ok T) -> result T U
(err U) -> result T U
(some T) -> option T
(none) -> option T
```

## collections

T is a concrete type; Row a struct. Scalar sort keys: i64, f64, bool, str. Sort ascending, stable; strings compare UTF-8 bytes. unique keeps first occurrences. Only filter accepts a function name. Field selectors are literal. group_by preserves row order. index_by and map_finish reject duplicate keys. Map keys enumerate sorted; insertion returns a new value.

```text
(map T) -> map T  ; empty typed string-keyed map
(map_get map T str) -> option T  ; safe lookup
(map_put map T str T) -> map T  ; immutable insert/replace
(map_remove map T str) -> map T  ; immutable removal
(map_has map T str) -> bool  ; key membership
(map_keys map T) -> [str]  ; unsigned UTF-8 byte-sorted keys, including NUL
(map_values map T) -> [T]  ; same deterministic order as map_keys
(array_get [T] i64) -> option T  ; safe lookup
(array_set [T] i64 T) -> [T]  ; immutable replacement, checked bounds
(array_slice [T] start:i64 count:i64) -> [T]  ; checked bounds
(array_cat [T] [T]) -> [T]  ; immutable concatenation
(with Row field=value ...) -> Row  ; immutable validated named updates
(sort [T]) -> [T]  ; stable ascending scalar sort, strings by unsigned UTF-8 bytes
(reverse [T]) -> [T]  ; fresh reverse-order array
(unique [T]) -> [T]  ; keep first occurrence of each scalar, in input order
(sum [N]) -> N  ; checked i64 or finite f64, in input order; zero for empty
(min [T]) -> option T  ; lowest scalar, none for empty
(max [T]) -> option T  ; highest scalar, none for empty
(contains [T] T) -> bool  ; structural membership
(sort_by [Row] field) -> [Row]  ; stable, literal field
(index_by [Row] field:str) -> result map Row str  ; unique str key or err duplicate_key
(group_by [Row] field:str) -> map [Row]  ; group in input order by str field
(filter [T] predicate:T->bool) -> [T]  ; static function predicate:T->bool, evaluated once per element
(map_push builder map T str T) -> builder map T  ; append str-keyed entry to a local (buf map T capacity)
(map_finish builder map T) -> result map T str  ; batch materialize singleton entries and reject duplicate keys
```

## text

str_chars, str_char, str_slice and str_find use Unicode scalar positions; #, pad widths and regex_search use UTF-8 bytes. Case folding and whitespace are ASCII. Regex supports ^ $ . ASCII classes/ranges and ? * +, no alternation or groups. Match covers all input; search returns first byte offset or -1. str_format substitutes {} and escapes {{ }}. Empty delimiters/needles for splitting/replacement trap.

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

## math

Canonical signed decimal strings, scale 0..9, signed i64 scaled result. Modes: 0 truncate, 1 nearest ties away, 2 nearest ties to even, 3 floor. Round inputs to scale before exact-scale arithmetic. Multiply/divide truncate. Invalid decimals, scale, domain, overflow or empty statistics trap. Statistics: 1..4096 items, population unless sample specified.

```text
(decimal_add str str scale:i64) -> str
(decimal_sub str str scale:i64) -> str
(decimal_mul str str scale:i64) -> str
(decimal_div str str scale:i64) -> str
(decimal_round str scale:i64 mode:i64) -> str  ; explicit mode
(decimal_sqrt str scale:i64 mode:i64) -> str
(decimal_pow str exponent:i64 scale:i64) -> str  ; exponent 0..18
(decimal_mean [str] scale:i64 mode:i64) -> str
(decimal_variance [str] scale:i64 mode:i64) -> str
(decimal_stddev [str] scale:i64 mode:i64) -> str
(decimal_median [str] scale:i64) -> str
(decimal_range [str] scale:i64) -> str
(decimal_compare str str) -> i64
(decimal_abs str scale:i64) -> str
(decimal_negate str scale:i64) -> str
(decimal_quantize str scale:i64 mode:i64) -> str
(decimal_percent str str scale:i64) -> str
(decimal_clamp str str str) -> str
(decimal_reciprocal str scale:i64 mode:i64) -> str
(decimal_square str scale:i64) -> str
(decimal_cube str scale:i64) -> str
(decimal_total [str] scale:i64) -> str
(decimal_mean_abs_deviation [str] scale:i64 mode:i64) -> str
(decimal_sample_variance [str] scale:i64 mode:i64) -> str
(decimal_quantize_mode str scale:i64 mode:i64) -> str
(decimal_sign str) -> i64
(decimal_is_zero str scale:i64) -> bool
(decimal_sum [str] scale:i64) -> str
(decimal_is_negative str) -> bool
(decimal_hypot str str scale:i64) -> str
```

## csv

Rows must be rectangular. Comma delimiter; doubled quotes, quoted multiline cells, LF/CRLF. csv_encode emits LF without trailing newline. Typed rows: pass a flat struct name, not a string. First row must name all fields once, any order. Cells: str, i64, f64, bool (true/false); no trimming. Check err before using output.

```text
(table_decode Row [[str]]) -> result [Row] str
(csv_decode Row str) -> result [Row] str  ; strict rectangular CSV, checked header mapping and scalar columns
(csv_parse str) -> result [[str]] str  ; strict rectangular CSV with RFC-style quoted fields
(csv_encode [[str]]) -> result str str  ; deterministic CSV encoding
(csv_select [[str]] headers:[str]) -> result [[str]] str  ; select unique header columns
```

## dates

Proleptic Gregorian YYYY-MM-DD, years 0001..9999. Dates are days since 1970-01-01. Timestamps are Unix seconds, strict YYYY-MM-DDTHH:MM:SSZ or ±HH:MM up to 14:00. Format UTC. No leap seconds, fractions or local timezone. Month addition clamps. ISO durations use whole seconds (days, hours, minutes, seconds).

```text
(date_parse str) -> result i64 str  ; Gregorian YYYY-MM-DD to days since 1970-01-01
(date_format i64) -> result str str  ; canonical YYYY-MM-DD
(date_add_days i64 amount:i64) -> result i64 str  ; checked day addition
(date_add_months i64 amount:i64) -> result i64 str  ; clamp to the last day of the target month
(date_diff_days i64 i64) -> result i64 str  ; left minus right
(date_weekday i64) -> result i64 str  ; Monday=1 through Sunday=7
(date_is_leap_year year:i64) -> result bool str  ; Gregorian year 1..9999
(timestamp_parse str) -> result i64 str  ; ISO timestamp with explicit offset or Z to Unix seconds
(timestamp_format i64) -> result str str  ; UTC with Z
(timestamp_date i64) -> result i64 str  ; UTC day since epoch
(date_at_utc i64) -> result i64 str  ; UTC midnight, Unix seconds
(timestamp_add_seconds i64 amount:i64) -> result i64 str
(timestamp_diff_seconds i64 i64) -> result i64 str  ; left minus right
(timestamp_parse_offset str) -> result i64 str  ; explicit numeric ISO offset required
(duration_parse str) -> result i64 str  ; ISO whole seconds
(duration_format i64) -> result str str  ; signed ISO duration
(timestamp_add_duration i64 i64) -> result i64 str
(date_month_length year:i64 month:i64) -> result i64 str  ; days in month
(timestamp_parts i64) -> result [i64] str  ; UTC year, month, day, hour, minute, second
(date_from_parts year:i64 month:i64 day:i64) -> result i64 str  ; days since epoch
```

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

## formats

json_decode requires exact fields; json_decode_fields ignores extra struct fields recursively, still requires declared ones. Pass the type itself, not a string. JSON Pointer returns encoded JSON text; escape ~ as ~0 and / as ~1. XML returns a tree with name, attributes, text, children; no DTD. YAML supports only flat block maps. Use json_decode on returned JSON text.

```text
(json_decode T str) -> result T str
(json_encode T) -> str
(json_decode_fields T str) -> result T str
(xml_decode str) -> result str str  ; bounded XML tree encoded as compact JSON
(yaml_decode str) -> result str str  ; bounded flat YAML mapping encoded as compact JSON
(xml_escape str) -> str  ; XML text and attribute escaping
(xml_unescape str) -> result str str  ; decode five predefined XML entities
(json_pointer str pointer:str) -> result str str  ; RFC 6901 query returning compact JSON
(yaml_quote str) -> str  ; quote text as a YAML string scalar
(xml_valid str) -> bool  ; XML subset validity check
(yaml_valid str) -> bool  ; supported YAML subset validity check
(json_pointer_exists str pointer:str) -> bool  ; true iff selection succeeds
(xml_text_decode str) -> result str str  ; predefined XML entity decoding
(xml_name str) -> result str str  ; validate and return an XML name token
(yaml_parse str) -> result str str  ; parse supported flat YAML mapping
(xml_attribute_escape str) -> str  ; escape XML attribute text
(xml_entity_decode str) -> result str str  ; decode predefined entities only
(json_pointer_get str pointer:str) -> result str str  ; RFC 6901 query
(utf8_valid str) -> bool  ; validate UTF-8 bytes
(format_bytes str) -> i64  ; UTF-8 byte length
(format_input_fits str) -> bool  ; check parser byte limit
(yaml_text_escape str) -> str  ; quote text as a YAML string scalar
(yaml_decode_compact str) -> result str str  ; supported flat YAML mapping to JSON
```

## archive

Bytes are [i64] in 0..255. One gzip member, one named ZIP output, multiple ZIP entries readable. Relative safe file names only. No extraction to disk. 8 MiB and expansion bounds apply.

```text
(archive_gzip_encode [i64]) -> result [i64] str  ; one gzip member
(archive_gzip_decode [i64]) -> result [i64] str  ; validate gzip header, DEFLATE, CRC32 and ISIZE
(archive_zip_create [i64] str) -> result [i64] str  ; one named file
(archive_zip_list [i64]) -> result [str] str  ; safe archive entry names
(archive_zip_get [i64] str) -> result [i64] str  ; read a stored or DEFLATE entry in memory
```

## stream

Pass carry, next UTF-8 chunk and final bool. First output item is next carry; remainder are complete records. Final flush emits a trailing fragment. LF/CRLF; CSV preserves quoted newlines. 1 MiB carry, 8 MiB combined, at most 100000 records.

```text
(stream_lines carry:str chunk:str final:bool) -> result [str] str
(stream_csv_records carry:str chunk:str final:bool) -> result [str] str  ; quote-aware CSV record framing preserving raw record text
```

## effects

Host operations return err capability_denied in authoring MCP and source tests. No ambient access. See apodexis://guide/effects for CLI/serving distinctions.

```text
(fs_read relative_path:str) -> result str str  ; UTF-8 file read under explicit read root. Denied in authoring MCP
(fs_write relative_path:str contents:str) -> result i64 str  ; atomic write under explicit write root. Denied in authoring MCP
(env_get name:str) -> result str str  ; operator-allowlisted environment name. Denied in authoring MCP
(clock_ms) -> result i64 str
(random_hex bytes:i64) -> result str str
(http_get exact_url:str) -> result str str
(http_request strict_request_json:str) -> result str str
(pqc_seal strict_request_json:str) -> result str str
(pqc_open strict_request_json:str) -> result str str
(sqlite_query str) -> result str str
(fs_read_chunk str) -> result str str
```
