# Apodexis · single-page reference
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
- `(# xs)` array/map size or UTF-8 byte length. Index from 0. `(array_get xs i)` returns an option. `(cat a b)` joins two strings. `(str_i64 n)` formats; `(parse_i64 s)` returns `result i64 str`. `(map T)` creates a map; `(map_get m key)` returns an option, `S m (map_put m key value)` writes back. Keys enumerate in UTF-8 byte order.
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

Verify exact source and run representative inputs. Host calls denied in MCP. Uncaught traps include overflow, division by zero, indexing, capacity and resource exhaustion.

## Builtins

Notation: `(name positional_types) -> return_type`; labels like `scale:i64` describe positions, not named arguments. T, U, N and Row are placeholders. Existing functions take precedence over extension names.

## basic
N=i64 or f64 of matching type. Boolean operands are eager.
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
(# array_map_or_str) -> i64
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
Sort: stable ascending, literal field for sort_by. unique keeps first occurrences. group_by keeps row order. index_by/map_finish reject duplicate keys. filter needs a named predicate.
```text
(map T) -> map T
(map_get map T str) -> option T
(map_put map T str T) -> map T
(map_remove map T str) -> map T
(map_has map T str) -> bool
(map_keys map T) -> [str]
(map_values map T) -> [T]
(array_get [T] i64) -> option T
(array_set [T] i64 T) -> [T]
(array_slice [T] start:i64 count:i64) -> [T]
(array_cat [T] [T]) -> [T]
(with Row field=value ...) -> Row
(sort [T]) -> [T]
(reverse [T]) -> [T]
(unique [T]) -> [T]
(sum [N]) -> N
(min [T]) -> option T
(max [T]) -> option T
(contains [T] T) -> bool
(sort_by [Row] field) -> [Row]
(index_by [Row] field:str) -> result map Row str
(group_by [Row] field:str) -> map [Row]
(filter [T] predicate:T->bool) -> [T]
(map_push builder map T str T) -> builder map T
(map_finish builder map T) -> result map T str
```

## text
str_char, str_slice, str_find use Unicode scalar positions; # and padding use UTF-8 bytes. regex_search: byte offset or -1. ASCII case/space. Empty split delimiters trap.
```text
(str_chars str) -> i64
(str_char str i64) -> option str
(str_slice str start:i64 count:i64) -> str
(str_find str str) -> option i64
(str_split str delimiter:str) -> [str]
(str_trim str) -> str
(str_replace str needle:str replacement:str) -> str
(str_lower_ascii str) -> str
(str_upper_ascii str) -> str
(parse_i64 str) -> result i64 str
(parse_f64 str) -> result f64 str
(str_i64 i64) -> str
(str_f64 f64) -> str
(regex_match pattern:str str) -> result bool str
(regex_search pattern:str str) -> result i64 str
(str_format str [str]) -> result str str
(str_normalize str) -> str
(str_join [str] separator:str) -> str
(str_starts_with str str) -> bool
(str_ends_with str str) -> bool
(str_contains str needle:str) -> bool
(str_repeat str count:i64) -> str
(str_pad_left str width:i64) -> str
(str_pad_right str width:i64) -> str
(str_reverse str) -> str
(str_count str) -> i64
(str_replace_first str needle:str replacement:str) -> str
(str_replace_all str needle:str replacement:str) -> str
(str_slug_ascii str) -> str
(str_is_ascii str) -> bool
(str_hex_encode str) -> str
(str_hex_decode str) -> result str str
```

## math
Decimal strings: scale 0..9. Modes: 0 truncate, 1 nearest ties away, 2 nearest ties to even, 3 floor. Exact arithmetic requires representable inputs. Overflow traps. Multiply/divide truncate. Radians, row-major matrices, xyzw quaternions.
```text
(decimal_add str str scale:i64) -> str
(decimal_sub str str scale:i64) -> str
(decimal_mul str str scale:i64) -> str
(decimal_div str str scale:i64) -> str
(decimal_round str scale:i64 mode:i64) -> str
(decimal_sqrt str scale:i64 mode:i64) -> str
(decimal_pow str exponent:i64 scale:i64) -> str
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
(sin f64) -> f64
(cos f64) -> f64
(tan f64) -> f64
(asin f64) -> f64
(acos f64) -> f64
(atan f64) -> f64
(sqrt f64) -> f64
(cbrt f64) -> f64
(fabs f64) -> f64
(exp f64) -> f64
(exp2 f64) -> f64
(log f64) -> f64
(log2 f64) -> f64
(log10 f64) -> f64
(floor f64) -> f64
(ceil f64) -> f64
(round f64) -> f64
(trunc f64) -> f64
(sinh f64) -> f64
(cosh f64) -> f64
(tanh f64) -> f64
(atan2 f64 f64) -> f64
(pow f64 f64) -> f64
(hypot f64 f64) -> f64
(fmod f64 f64) -> f64
(fmin f64 f64) -> f64
(fmax f64 f64) -> f64
(clamp f64 f64 f64) -> f64
(lerp f64 f64 f64) -> f64
(is_finite f64) -> bool
(vec_add [f64] [f64]) -> [f64]
(vec_sub [f64] [f64]) -> [f64]
(vec_dot [f64] [f64]) -> f64
(vec_distance [f64] [f64]) -> f64
(vec_len [f64]) -> f64
(vec_unit [f64]) -> [f64]
(vec_scale [f64] f64) -> [f64]
(vec_cross [f64] [f64]) -> [f64]
(mat_identity i64) -> [[f64]]
(mat_transpose [[f64]]) -> [[f64]]
(mat_mul [[f64]] [[f64]]) -> [[f64]]
(mat_vec [[f64]] [f64]) -> [f64]
(mat_inverse [[f64]]) -> [[f64]]
(quat_axis [f64] f64) -> [f64]
(quat_euler [f64]) -> [f64]
(quat_from_to [f64] [f64]) -> [f64]
(quat_mul [f64] [f64]) -> [f64]
(quat_inv [f64]) -> [f64]
(quat_rotate [f64] [f64]) -> [f64]
(quat_matrix [f64]) -> [[f64]]
(quat_slerp [f64] [f64] f64) -> [f64]
```

## csv
Rectangular; quoted newlines, doubled quotes. Decode with flat struct name; exact headers once each, any order.
```text
(table_decode Row [[str]]) -> result [Row] str
(csv_decode Row str) -> result [Row] str
(csv_parse str) -> result [[str]] str
(csv_encode [[str]]) -> result str str
(csv_select [[str]] headers:[str]) -> result [[str]] str
```

## dates
Gregorian YYYY-MM-DD, days since 1970-01-01. Month shifts clamp to month end. Unix seconds, Z or offset up to ±14:00.
```text
(date_parse str) -> result i64 str
(date_format i64) -> result str str
(date_add_days i64 amount:i64) -> result i64 str
(date_add_months i64 amount:i64) -> result i64 str
(date_diff_days i64 i64) -> result i64 str
(date_weekday i64) -> result i64 str
(date_is_leap_year year:i64) -> result bool str
(timestamp_parse str) -> result i64 str
(timestamp_format i64) -> result str str
(timestamp_date i64) -> result i64 str
(date_at_utc i64) -> result i64 str
(timestamp_add_seconds i64 amount:i64) -> result i64 str
(timestamp_diff_seconds i64 i64) -> result i64 str
(timestamp_parse_offset str) -> result i64 str
(duration_parse str) -> result i64 str
(duration_format i64) -> result str str
(timestamp_add_duration i64 i64) -> result i64 str
(date_month_length year:i64 month:i64) -> result i64 str
(timestamp_parts i64) -> result [i64] str
(date_from_parts year:i64 month:i64 day:i64) -> result i64 str
```

## binary
Bytes 0..255. Padded Base64 with zero spare bits. hex_decode needs lowercase. Pack floats as arrays. JSON fragments must be valid or trap.
```text
(bytes_check [i64]) -> result [i64] str
(bytes_length [i64]) -> result i64 str
(bytes_concat [i64] [i64]) -> result [i64] str
(bytes_slice [i64] start:i64 count:i64) -> result [i64] str
(text_to_bytes str) -> [i64]
(bytes_to_text [i64]) -> result str str
(base64_encode [i64]) -> result str str
(base64_decode str) -> result [i64] str
(hex_encode [i64]) -> result str str
(hex_decode str) -> result [i64] str
(sha256 [i64]) -> str
(sha256_text str) -> str
(sha256_join [i64] [i64]) -> str
(bytes_equal [i64] [i64]) -> result bool str
(bytes_compare [i64] [i64]) -> result i64 str
(bytes_find [i64] needle:[i64]) -> result i64 str
(bytes_reverse [i64]) -> result [i64] str
(bytes_repeat [i64] count:i64) -> result [i64] str
(bytes_xor [i64] [i64]) -> result [i64] str
(bytes_pad [i64] target:i64 pad_byte:i64) -> result [i64] str
(pack_u16_le i64) -> [i64]
(unpack_u16_le [i64] offset:i64) -> i64
(pack_u32_le i64) -> [i64]
(unpack_u32_le [i64] offset:i64) -> i64
(pack_i32_le i64) -> [i64]
(unpack_i32_le [i64] offset:i64) -> i64
(pack_i64_le i64) -> [i64]
(unpack_i64_le [i64] offset:i64) -> i64
(pack_f32_le [f64]) -> [i64]
(unpack_f32_le [i64] offset:i64) -> f64
(pack_f64_le [f64]) -> [i64]
(unpack_f64_le [i64] offset:i64) -> f64
(pack_u16_be i64) -> [i64]
(unpack_u16_be [i64] offset:i64) -> i64
(pack_u32_be i64) -> [i64]
(unpack_u32_be [i64] offset:i64) -> i64
(pack_i32_be i64) -> [i64]
(unpack_i32_be [i64] offset:i64) -> i64
(pack_i64_be i64) -> [i64]
(unpack_i64_be [i64] offset:i64) -> i64
(pack_f32_be [f64]) -> [i64]
(unpack_f32_be [i64] offset:i64) -> f64
(pack_f64_be [f64]) -> [i64]
(unpack_f64_be [i64] offset:i64) -> f64
(bytes_join [[i64]]) -> [i64]
(json_members str) -> map str
(json_elements str) -> [str]
(json_object map str) -> str
(json_array [str]) -> str
```

## formats
Pass types unquoted. json_decode_fields ignores extras. JSON Pointer: ~ becomes ~0, / becomes ~1. Decode selected JSON text. XML subset; flat YAML maps.
```text
(json_decode T str) -> result T str
(json_encode T) -> str
(json_decode_fields T str) -> result T str
(xml_decode str) -> result str str
(yaml_decode str) -> result str str
(xml_escape str) -> str
(xml_unescape str) -> result str str
(json_pointer str pointer:str) -> result str str
(yaml_quote str) -> str
(xml_valid str) -> bool
(yaml_valid str) -> bool
(json_pointer_exists str pointer:str) -> bool
(xml_text_decode str) -> result str str
(xml_name str) -> result str str
(yaml_parse str) -> result str str
(xml_attribute_escape str) -> str
(xml_entity_decode str) -> result str str
(json_pointer_get str pointer:str) -> result str str
(utf8_valid str) -> bool
(format_bytes str) -> i64
(format_input_fits str) -> bool
(yaml_text_escape str) -> str
(yaml_decode_compact str) -> result str str
```

## archive
In memory only; single gzip member, safe relative ZIP names. 8 MiB and expansion limits.
```text
(archive_gzip_encode [i64]) -> result [i64] str
(archive_gzip_decode [i64]) -> result [i64] str
(archive_zip_create [i64] str) -> result [i64] str
(archive_zip_list [i64]) -> result [str] str
(archive_zip_get [i64] str) -> result [i64] str
```

## stream
UTF-8 LF/CRLF: item 0 is next carry, then complete records. Flush final=true. CSV keeps quoted newlines.
```text
(stream_lines carry:str chunk:str final:bool) -> result [str] str
(stream_csv_records carry:str chunk:str final:bool) -> result [str] str
```

## effects
Streams: build --cli or --server (loopback TCP), [str] to i64. Otherwise cli_read returns err, writers 77. asset_read needs --server --asset-root. Other host calls need operator grants.
```text
(fs_read relative_path:str) -> result str str
(fs_write relative_path:str contents:str) -> result i64 str
(env_get name:str) -> result str str
(clock_ms) -> result i64 str
(random_hex bytes:i64) -> result str str
(http_get exact_url:str) -> result str str
(http_request strict_request_json:str) -> result str str
(pqc_seal strict_request_json:str) -> result str str
(pqc_open strict_request_json:str) -> result str str
(sqlite_query str) -> result str str
(fs_read_chunk str) -> result str str
(cli_read count:i64) -> result [i64] str
(cli_write [i64]) -> i64
(cli_print str) -> i64
(cli_error str) -> i64
(asset_read str) -> result [i64] str
```
