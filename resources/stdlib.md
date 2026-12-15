# Apodexis standard library: every implemented builtin

The standard library provides pure operations (including special `with` and `json_decode` lowering)
and explicitly controlled host operations. See also **Extended standard library** below. Core primitives and essential pure
libraries are listed below by canonical name. The short calls `trim`, `split`, `join`,
`replace`, `repeat`, `normalize`, `starts_with` and `ends_with` omit `str_`.
`lower` and `upper` mean `str_lower_ascii` and `str_upper_ascii`. The same
signatures apply. A declaration with a short name takes precedence. All calls are prefix
expressions on one source line. In signatures below, T is notation for the
actual concrete type, not a user-defined generic parameter. Numeric operations
have exactly two operands unless stated otherwise.

| Names | Signature / behavior |
| --- | --- |
| `+`, `-`, `*`, `/` | `(operator a b)`: matching i64 or matching f64 -> same numeric type. Integer division truncates toward zero. Division by zero traps. |
| `%` | `(% a b)`: i64, i64 -> i64 remainder; zero divisor traps. |
| `=`, `!=` | `(operator a b)`: matching non-builder types -> bool; structural comparison for arrays/structs/variants. |
| `<`, `<=`, `>`, `>=` | `(operator a b)`: matching numeric types -> bool. Not string ordering. |
| `!` | `(! value)`: bool -> bool negation. |
| `&`, `\|` | `(operator a b)`: bool, bool -> bool. Both operands evaluate; no short-circuiting. The actual disjunction builtin is `|`. |
| `cat` | `(cat a b)`: str, str -> str concatenation. Exactly two strings. |
| `#` | `(# value)`: array, map or str -> i64. Arrays count elements, maps count keys, strings count UTF-8 bytes. |
| `@` | `values[index]`, canonical `(@ values index)`: [T], i64 -> T, zero-based. Negative or out-of-range index traps. No string indexing. |
| `.` | `value.field`, canonical `(. value field)`: declared struct -> field type; no dynamic properties or methods. |
| `buf` | `(buf T capacity)`: type T and i64 capacity -> builder T. Capacity must be nonnegative. |
| `push` | `(push buffer item)`: builder T, T -> updated builder T. Exceeding capacity traps. Save its returned value. |
| `finish` | `(finish buffer)`: builder T -> [T]. |
| `count` | `(count buffer)`: builder T -> i64 current element count. |
| `cap` | `(cap buffer)`: builder T -> i64 fixed capacity. |
| `i64` | `(i64 value)`: i64/f64 -> i64; f64 conversion truncates toward zero and saturates out-of-range values. |
| `f64` | `(f64 value)`: i64/f64 -> f64; large i64 values can lose precision. |
| `ok` | `(ok value)`: payload T -> result T E, using an expected result type. |
| `err` | `(err error)`: payload E -> result T E, using an expected result type. |
| `some` | `(some value)`: payload T -> option T, using an expected option type. |
| `none` | `(none)`: no argument -> option T, using an expected option type. |

`P buffer item` is a statement, not a thirtieth builtin. It lowers exactly to
`S buffer (push buffer item)`: one fuel-charged binding update, with immutable
alias snapshots, normal item typing, eager item evaluation and capacity traps.

`buf`'s type argument can be nested or named, e.g. `(buf [i64] 3)` or
`(buf Point 3)`. It is not a quoted string or generic bracket expression.
Use `array_cat`, `array_get`, `array_set`, `array_slice`, and `with` for immutable
value operations; the string/conversion/map additions are documented below.
Use `sort` for scalar arrays or `sort_by` for record fields. There is no reflection. Use `json_encode`/`json_decode` for typed JSON
documents, and loops
and builders when incremental array construction is needed. For an upper-bound number of appended items,
choose a capacity that covers that bound; allocation does not extend capacity.
Builders are values: assigning one copies its logical state; later push/finish
results do not mutate existing bindings. `finish` returns an array and does not
change the builder's type or make it serializable.

```apodexis
M doubled

F double_values values:[i64]->[i64]
  L out (buf i64 (# values))
  E value values
    P out (* value 2)
  A (= (count out) (# values))
  A (= (cap out) (# values))
  R (finish out)

F main input:[i64]->[i64]
  R (double_values input)

X empty
  A (= (double_values []) [])

X values
  A (= (double_values [1 -2 0]) [2 -4 0])
```

## Runtime traps and limits

Index/builder-capacity errors, division by zero, assertion failure, explicit
`Z "message"`, invalid entrypoint ABI input, fuel exhaustion, and configured input/output
limits are errors, not implicit error variants. Typed JSON and table decoders return malformed
documents as explicit result errors, without catching resource traps. No `try`, exception catch, or
`traps` expression is implemented. Test valid behavior with `X`/`A`; examine
expected-error behavior with explicit `apodexis_run` calls and their diagnostics.
Do not use unchecked indexing merely because a bool expression has a guard.

Each executed statement consumes one fuel unit; each while/each iteration also
consumes two additional fuel units.
Legacy builtins retain their original fuel behavior. Extended operations may
also charge for traversal, comparison and byte processing. Statements inside
a helper still cost fuel. Local programs count fuel without imposing a default
budget. Explicit limits and `--bounded` are available to local callers. `apodexis_run` requires explicit
`limits`; input/output byte limits are independent of fuel. The `apodexis_run`
input schema defines the caller-selected limit fields and accepted ranges.
Caller-selected limits do not remove the separate runtime and worker bounds.

## Essential pure libraries

All functions retain prefix call syntax. No locale-dependent Unicode case rules
are implied: the two case-conversion operations change ASCII letters only.

| Name | Signature and exact behavior |
| --- | --- |
| str_chars | str -> i64 Unicode scalar count; `#` still counts UTF-8 bytes. |
| str_char | str, i64 -> option str; one scalar, none for invalid index. |
| str_slice | str, i64 start, i64 count -> str; scalar units, nonnegative checked bounds. |
| str_find | str, str -> option i64; first scalar index; empty needle matches zero. |
| str_split | str, str delimiter -> [str]; delimiter must be nonempty; empty segments preserved. |
| str_trim | str -> str; trim ASCII space/tab/newline/carriage-return/form-feed/vertical-tab. |
| str_replace | str, str needle, str replacement -> str; nonempty needle, all nonoverlapping matches. |
| str_lower_ascii / str_upper_ascii | str -> str; other scalars and NUL preserved. |
| parse_i64 | str -> result i64 str; full optional-minus decimal token, checked range. |
| parse_f64 | str -> result f64 str; full finite decimal/exponent token, finite underflow accepted. |
| str_i64 | i64 -> str decimal formatting. |
| str_f64 | finite f64 -> str round-trip spelling; nonfinite runtime value traps. |
| map | `(map T)` -> map T; empty typed string-keyed map. |
| map_get | map T, str -> option T. |
| map_put | map T, str, T -> new map T with insert/replacement. |
| map_remove | map T, str -> new map T without key; missing key is harmless. |
| map_has | map T, str -> bool. |
| map_keys / map_values | map T -> [str] / [T], sorted unsigned UTF-8 key order. |
| array_get | [T], i64 -> option T; negative/out-of-range returns none. |
| array_set | [T], i64, T -> [T]; new array, checked index. |
| array_slice | [T], i64 start, i64 count -> [T]; new array, checked bounds. |
| array_cat | [T], [T] -> new [T]. |
| with | `(with record field=value ...)` -> same record type; named immutable updates. |
| json_decode | `(json_decode T text)` -> result T str; concrete JSON-compatible type marker, str evaluated once. See below. |

`parse_i64`/`parse_f64` reject whitespace, leading plus, trailing data, embedded NUL, overflow,
NaN and infinity. Parse failure is `(err "invalid i64")` or `(err "invalid f64")`.
Slices/array replacement trap on invalid bounds; empty split/replace patterns
trap. These are not implicit option/result failures.

```apodexis
M library_example
T Row struct
  name:str
  score:i64
F main->map i64
  L row (Row name="alpha" score=2)
  L revised (with row score=4)
  L scores (map i64)
  R (map_put scores revised.name revised.score)
X snapshots
  L original [1 2]
  L revised (array_set original 0 9)
  A (= original [1 2])
  A (= revised [9 2])
  A (= (str_slice "aé😀" 1 2) "é😀")
```

## JSON encoding and HTTP module

`(json_encode value)` (56) returns `str` using existing checked JSON eligibility,
including tagged option/result map payloads. Direct option/result, enums,
builders and ineligible nested shapes are rejected. Evaluation is once; aliases,
arena/fuel and normal resource traps are preserved. Nested nonfinite f64 traps
R999 instead of encoding null. For outbound documents use `h::text (json_encode
payload)` with an explicit content-type header.

`http_request` (1007) takes strict Request JSON text and returns Response JSON text
or a payload-free error token. The ordinary sibling module at
`examples/http_client/http.apx` provides Body/Header/Request/Response and
text/header/body_text/request helpers. Its record names are not reserved types.
See `docs/http-client.md` for exact fields, canonical padded base64, seven methods,
strict v2 grants, framing/bounds, TLS and post-send effect uncertainty.

## Typed JSON documents

`(json_decode T text)` takes a concrete type marker and one `str` expression,
evaluated exactly once. It returns `result T str` without an expected-type hint.
T must satisfy the existing JSON input schema rules: primitives, arrays, typed
maps and exact-field structs, with the existing tagged option/result map-payload
exception. Direct option/result, enum, builder and unresolved targets are rejected
even by check-only tools. No dynamic schema or `any` value is introduced.

Success normalizes values exactly like entrypoint input: i64 accepts only an
in-range integer token (not bool, float or numeric text); f64 accepts integer or
finite floating numbers, including subnormal/underflow values. Structs retain
declaration order; maps sort by unsigned UTF-8 key bytes, including embedded NUL.
JSON whitespace, UTF-8, escapes/surrogates and trailing-data checks remain strict.
Escaped JSON NUL is allowed in strings/keys; raw NUL bytes are not ignored.

A101/A102/A103 and A104/`duplicate_field` `abi_input` failures return `err` with the stable diagnostic kind,
such as `invalid_json`, `numeric_out_of_range`, `type_mismatch`, `missing_field`,
`extra_field`, `duplicate_field` or `type_nesting_limit_exceeded`. No document text or diagnostic
message is returned. All other failures propagate, including operand
traps, R204 memory exhaustion and, under the worker policy, R202 when decoded
text exceeds 8 MiB. Local execution has no implicit JSON size quota.
Decode retains existing values/snapshots and does not reset the arena. It adds no
per-builtin fuel surcharge; helper statements and existing hard budgets still apply.

Complete example (save as `decode_example.apx`, then run
`apodexis test decode_example.apx --json`; `run --input` takes a JSON **string**
containing the document, e.g. `"{\"label\":\"demo\",\"ports\":[80,443]}"`):

```apodexis
M decode_example
T Settings struct
  label:str
  ports:[i64]
F main text:str->result Settings str
  R (json_decode Settings text)
X valid
  C (main "{\"ports\":[80,443],\"label\":\"demo\"}")
    ok settings
      A (= settings.label "demo")
      A (= settings.ports [80 443])
    err problem
      A false
X missing
  C (main "{\"label\":\"demo\"}")
    ok settings
      A false
    err problem
      A (= problem "missing_field")
```

## Typed field projection

`(json_decode_fields T text) -> result T str` (pure opcode 57) has the same
concrete JSON type-marker eligibility and once-only text evaluation as
`json_decode`. It requires all selected struct fields and returns a fresh
normalized struct in declaration order, ignoring extra struct fields recursively
through arrays and map values. Map entries and tagged option/result wrappers are
not projected away. Unknown fields must still contain valid JSON with unique
names; escaped duplicates and NUL-suffixed keys retain exact parser semantics.
Wrong/missing selected values, malformed/trailing JSON, numeric/UTF-8/depth
errors remain errors; resource failures and traps propagate without resetting
aliases or replacing the live outer trap. `json_decode`, entrypoint ABI checks
and `json_encode` remain strict/unchanged. No host permission is required.
See [repo brief](../docs/repo-brief.md) for a native fixed-policy API workflow.

## Explicit host operations

| Name | Signature |
| --- | --- |
| fs_read | str relative_path -> result str str; UTF-8 regular file. |
| fs_write | str relative_path, str text -> result i64 str; atomically replace/create file, return bytes written. |
| env_get | str name -> result str str; one operator-allowlisted environment value. |
| clock_ms | zero args -> result i64 str; Unix wall-clock milliseconds. |
| random_hex | i64 bytes -> result str str; entropy encoded as hex, 0..256 bytes. |
| http_get | str exact_url -> result str str; allowlisted HTTP(S) GET, UTF-8 2xx body only. |
| http_request | str strict_request_json -> result str str; native HTTP status/headers/trailers/body document, operator v2/v3 CLI or serving grants only. |
| pqc_seal | str strict_seal_json -> result str str; standard CMS Envelope JSON, CLI v3 public-key grant only (1008). |
| pqc_open | str strict_open_json -> result str str; authenticated Body JSON, CLI v3 private-key grant only (1009). |
| fs_read_chunk | str JSON {path,offset,bytes} -> result str str; CLI-only v4 chunk_root, no implicit file grant. |
| sqlite_query | str JSON request -> result str str; optional SQLite CLI-only v4 named-statement grant. |

All are denied without an operator policy. CLI `run --capabilities policy.json`
activates an explicit v1, v2, v3 or data-only v4 host policy; a separate `serve --manifest` mode
can bind immutable per-tool policies and private HTTP header snapshots. Serving
callers cannot grant authority, and application-key fields/operations remain
disabled there. See [tool serving](../docs/tool-serving.md). In direct policies, the retained fields are read_root/write_root (absolute
directories), env (names), clock/random (bool), http_get (exact URLs), max_bytes
(1..1048576) and max_requests (1..1024; default 64). Unspecified grants are denied.
Requests use relative files under the supplied roots; absolute paths, `.`/`..`,
symlink traversal and nonregular/hardlinked files are rejected. CLI-only v4
selects either `chunk_root` or `sqlite` plus optional limits; it does not permit
legacy capabilities or serving. See [data profiles](../docs/stdlib/data.md). Writes use an
owned temporary file and rename; a post-rename durability failure may report an
error after replacement, so applications must not assume every error means no
write occurred. HTTP redirects, URL glob expansion, proxy/credential inheritance
and arbitrary shell commands are not enabled. Native HTTP uses a libc helper;
HTTPS needs the optional verified OpenSSL helper. Neither uses curl/libcurl.
V2 adds strict http origin/path/method/header grants, a reducible 1..5000 ms
deadline and an operator-only tls_ca_file snapshot. V3 defaults to required
TLS1.3/X25519MLKEM768/TLS_AES_256_GCM_SHA384; only explicit `tls_security: "standard"`
permits ordinary HTTP/TLS. V1/v2 preserve legacy modes and reject v3 fields.
See [HTTP client](../docs/http-client.md).

V3 additionally accepts up to 16 named `crypto_keys` slots: `public_key_file`
grants seal, `private_key_file` grants open; neither implies the other. Key files
are operator-owned, strictly checked and snapshotted into sealed memfds, outside
granted file roots. Guests pass slot names, never key bytes/paths or algorithms.
Seal input is `{key,body}`; open input is `{key,envelope}`. Body is exactly
`{encoding,data}` (`utf8` or canonical padded base64); Envelope is exactly
`{format,data}`, using `cms-authenveloped-mlkem768-aes256gcm-v1` and base64 DER.
Success is one JSON document inside the ordinary `result str str`.
The ordinary module `examples/pqc/pqc.apx` supplies typed seal/open wrappers.

The optional static OpenSSL 4.1+ helper performs standard CMS ML-KEM-768,
HKDF-SHA256, AES256-WRAP and AES256-GCM. Plaintext is released only after profile
validation and authentication; authorized malformed/tampered open requests return
payload-free `pqc_decrypt_failed`. `max_bytes` bounds content, DER has a separate
4096-byte allowance, and byte/frame/request/deadline limits remain independent.
`crypto_timeout_ms` only reduces the 5000 ms default. Missing slots/directions
return `pqc_key_denied`; missing helper returns `pqc_unavailable`. Key generation
is the separate operator CLI `pqc-keygen`, never a builtin or MCP tool.
Recipient SPKI pinning is not sender identity, signatures, replay protection or
forward secrecy. See [post-quantum encryption](../docs/post-quantum.md) for the
complete policy, exact profile, key security and error contract.

Native worker seccomp remains active; only a broker channel gains read/write
permission. Tests, verify, default MCP and standalone artifacts without a trusted
broker channel have no grants. Capability errors are ordinary result values;
resource/fuel/safety traps are still terminal. The broker enforces byte/request
bounds, and the native runtime/driver retain memory, CPU and wall deadlines.

<!-- generated extension signatures: tools/sync_stdlib.py -->

## Extended standard library

The following are additional checked operations. Existing declarations of the same name take precedence.
Only named `filter` predicates are callable as arguments. Selectors are literal field names.
Map builders use `(buf map T capacity)`; `map_push` returns a new builder snapshot.
Sorting is stable. `unique` preserves first occurrences. Input arrays remain unchanged.
Memory, output, depth and fuel exhaustion are terminal even for result-returning operations.

### Collections

- `sort`: (sort values) -> [T]; stable ascending scalar sort, strings by unsigned UTF-8 bytes.
- `reverse`: (reverse values) -> [T]; fresh reverse-order array.
- `unique`: (unique values) -> [T]; keep first occurrence of each scalar, in input order.
- `sum`: (sum values) -> T; checked i64 or finite f64, in input order; zero for empty.
- `min`: (min values) -> option T; lowest scalar, none for empty.
- `max`: (max values) -> option T; highest scalar, none for empty.
- `contains`: (contains values item) -> bool; structural membership.
- `sort_by`: (sort_by rows field) -> [Row]; stable ascending scalar field.
- `index_by`: (index_by rows field) -> result map Row str; unique str key or err duplicate_key.
- `group_by`: (group_by rows field) -> map [Row]; group in input order by str field.
- `filter`: (filter values predicate) -> [T]; static function predicate:T->bool, evaluated once per element.
- `map_push`: (map_push builder key item) -> builder map T; append str-keyed entry to a local (buf map T capacity).
- `map_finish`: (map_finish builder) -> result map T str; batch materialize singleton entries and reject duplicate keys.

### Table

- `table_decode`: (table_decode Row rows) -> result [Row] str; header plus [[str]] cells. Flat struct, exact names, checked scalar parsing.
- `csv_decode`: (csv_decode Row text) -> result [Row] str; strict rectangular CSV, checked header mapping and scalar columns.

### Csv

- `csv_parse`: (csv_parse text) -> result [[str]] str; strict rectangular CSV with RFC-style quoted fields
- `csv_encode`: (csv_encode rows) -> result str str; deterministic CSV encoding
- `csv_select`: (csv_select rows headers) -> result [[str]] str; select unique header columns

### Dates

- `date_parse`: (date_parse text) -> result i64 str; Gregorian YYYY-MM-DD to days since 1970-01-01
- `date_format`: (date_format days) -> result str str; canonical YYYY-MM-DD
- `date_add_days`: (date_add_days days amount) -> result i64 str; checked day addition
- `date_add_months`: (date_add_months days amount) -> result i64 str; clamp to the last day of the target month
- `date_diff_days`: (date_diff_days left right) -> result i64 str; left minus right
- `date_weekday`: (date_weekday days) -> result i64 str; Monday=1 through Sunday=7
- `date_is_leap_year`: (date_is_leap_year year) -> result bool str; Gregorian year 1..9999
- `timestamp_parse`: (timestamp_parse text) -> result i64 str; ISO timestamp with explicit offset or Z to Unix seconds
- `timestamp_format`: (timestamp_format seconds) -> result str str; UTC with Z
- `timestamp_date`: (timestamp_date seconds) -> result i64 str; UTC day since epoch
- `date_at_utc`: (date_at_utc days) -> result i64 str; UTC midnight, Unix seconds
- `timestamp_add_seconds`: (timestamp_add_seconds seconds amount) -> result i64 str
- `timestamp_diff_seconds`: (timestamp_diff_seconds left right) -> result i64 str; left minus right
- `timestamp_parse_offset`: (timestamp_parse_offset text) -> result i64 str; explicit numeric ISO offset required
- `duration_parse`: (duration_parse text) -> result i64 str; ISO whole seconds
- `duration_format`: (duration_format seconds) -> result str str; signed ISO duration
- `timestamp_add_duration`: (timestamp_add_duration timestamp seconds) -> result i64 str
- `date_month_length`: (date_month_length year month) -> result i64 str; days in month
- `timestamp_parts`: (timestamp_parts seconds) -> result [i64] str; UTC year, month, day, hour, minute, second
- `date_from_parts`: (date_from_parts year month day) -> result i64 str; days since epoch

### Text

- `regex_match`: (regex_match pattern text) -> result bool str; deterministic regular subset, full-string match
- `regex_search`: (regex_search pattern text) -> result i64 str; byte offset of first match or -1
- `str_format`: (str_format template [str]) -> result str str; sequential {} placeholders, {{ and }} escapes
- `str_normalize`: (str_normalize text) -> str; ASCII lowercase and collapse/trim ASCII whitespace
- `str_join`: (str_join [str] separator) -> str
- `str_starts_with`: (str_starts_with text prefix) -> bool
- `str_ends_with`: (str_ends_with text suffix) -> bool
- `str_contains`: (str_contains text needle) -> bool; empty needle is present
- `str_repeat`: (str_repeat text count) -> str; count must be nonnegative
- `str_pad_left`: (str_pad_left text width) -> str; pads with ASCII spaces
- `str_pad_right`: (str_pad_right text width) -> str; pads with ASCII spaces
- `str_reverse`: (str_reverse text) -> str; reverses Unicode scalar values
- `str_count`: (str_count text) -> i64; Unicode scalar count
- `str_replace_first`: (str_replace_first text needle replacement) -> str; first non-overlapping byte match
- `str_replace_all`: (str_replace_all text needle replacement) -> str; all non-overlapping matches
- `str_slug_ascii`: (str_slug_ascii text) -> str; lowercase ASCII alphanumerics separated by single dashes
- `str_is_ascii`: (str_is_ascii text) -> bool
- `str_hex_encode`: (str_hex_encode text) -> str; lowercase hex of UTF-8 bytes
- `str_hex_decode`: (str_hex_decode hex) -> result str str; accepts either hex case

### Math

Decimal scale 0..9. Modes: 0 truncate, 1 nearest ties away, 2 nearest ties to even, 3 floor. Arithmetic requires inputs exactly representable at the specified scale.

- `decimal_add`: (decimal_add left right scale) -> fixed-scale exact sum
- `decimal_sub`: (decimal_sub left right scale) -> fixed-scale exact difference
- `decimal_mul`: (decimal_mul left right scale) -> fixed-scale product
- `decimal_div`: (decimal_div numerator denominator scale) -> truncated quotient
- `decimal_round`: (decimal_round value scale mode) -> rounded fixed-scale decimal
- `decimal_sqrt`: (decimal_sqrt value scale mode) -> rounded nonnegative square root
- `decimal_pow`: (decimal_pow value exponent scale) -> fixed-scale integer power; exponent 0..18
- `decimal_mean`: (decimal_mean values scale mode) -> rounded arithmetic mean
- `decimal_variance`: (decimal_variance values scale mode) -> population variance
- `decimal_stddev`: (decimal_stddev values scale mode) -> population standard deviation
- `decimal_median`: (decimal_median values scale) -> median
- `decimal_range`: (decimal_range values scale) -> max minus min
- `decimal_compare`: (decimal_compare left right) -> -1, 0, or 1
- `decimal_abs`: (decimal_abs value scale) -> absolute value
- `decimal_negate`: (decimal_negate value scale) -> negated value
- `decimal_quantize`: (decimal_quantize value scale mode) -> fixed-scale decimal
- `decimal_percent`: (decimal_percent value percent scale) -> value times percent / 100
- `decimal_clamp`: (decimal_clamp value lower upper) -> value bounded inclusively
- `decimal_reciprocal`: (decimal_reciprocal value scale mode) -> 1 / value
- `decimal_square`: (decimal_square value scale) -> fixed-scale square
- `decimal_cube`: (decimal_cube value scale) -> fixed-scale cube
- `decimal_total`: (decimal_total values scale) -> fixed-scale total
- `decimal_mean_abs_deviation`: (decimal_mean_abs_deviation values scale mode) -> mean absolute deviation from mean
- `decimal_sample_variance`: (decimal_sample_variance values scale mode) -> unbiased sample variance
- `decimal_quantize_mode`: (decimal_quantize_mode value scale mode) -> fixed-scale decimal using explicit rounding
- `decimal_sign`: (decimal_sign value) -> -1, 0, or 1
- `decimal_is_zero`: (decimal_is_zero value scale) -> exact zero predicate
- `decimal_sum`: (decimal_sum values scale) -> fixed-scale total alias
- `decimal_is_negative`: (decimal_is_negative value) -> sign predicate
- `decimal_hypot`: (decimal_hypot x y scale) -> sqrt(x*x + y*y)

### Spatial

- `sin`: (sin x) -> f64; radians for angular operations; finite result required
- `cos`: (cos x) -> f64; radians for angular operations; finite result required
- `tan`: (tan x) -> f64; radians for angular operations; finite result required
- `asin`: (asin x) -> f64; radians for angular operations; finite result required
- `acos`: (acos x) -> f64; radians for angular operations; finite result required
- `atan`: (atan x) -> f64; radians for angular operations; finite result required
- `sqrt`: (sqrt x) -> f64; radians for angular operations; finite result required
- `cbrt`: (cbrt x) -> f64; radians for angular operations; finite result required
- `fabs`: (fabs x) -> f64; radians for angular operations; finite result required
- `exp`: (exp x) -> f64; radians for angular operations; finite result required
- `exp2`: (exp2 x) -> f64; radians for angular operations; finite result required
- `log`: (log x) -> f64; radians for angular operations; finite result required
- `log2`: (log2 x) -> f64; radians for angular operations; finite result required
- `log10`: (log10 x) -> f64; radians for angular operations; finite result required
- `floor`: (floor x) -> f64; radians for angular operations; finite result required
- `ceil`: (ceil x) -> f64; radians for angular operations; finite result required
- `round`: (round x) -> f64; radians for angular operations; finite result required
- `trunc`: (trunc x) -> f64; radians for angular operations; finite result required
- `sinh`: (sinh x) -> f64; radians for angular operations; finite result required
- `cosh`: (cosh x) -> f64; radians for angular operations; finite result required
- `tanh`: (tanh x) -> f64; radians for angular operations; finite result required
- `atan2`: (atan2 y x) -> f64; radians, atan2(y,x)
- `pow`: (pow a b) -> f64; finite result required
- `hypot`: (hypot a b) -> f64; finite result required
- `fmod`: (fmod a b) -> f64; finite result required
- `fmin`: (fmin a b) -> f64; finite result required
- `fmax`: (fmax a b) -> f64; finite result required
- `clamp`: (clamp x lo hi) -> f64; inclusive, ordered bounds
- `lerp`: (lerp a b t) -> f64; linear interpolation
- `is_finite`: (is_finite x) -> bool; finite predicate
- `vec_add`: (vec_add a b) -> [f64]; component sum
- `vec_sub`: (vec_sub a b) -> [f64]; component difference
- `vec_dot`: (vec_dot a b) -> f64; inner product
- `vec_distance`: (vec_distance a b) -> f64; Euclidean distance
- `vec_len`: (vec_len v) -> f64; Euclidean length
- `vec_unit`: (vec_unit v) -> [f64]; nonzero unit direction
- `vec_scale`: (vec_scale v s) -> [f64]; multiply by scalar
- `vec_cross`: (vec_cross a b) -> [f64]; right handed 3D cross product
- `mat_identity`: (mat_identity n) -> [[f64]]; square identity
- `mat_transpose`: (mat_transpose a) -> [[f64]]; rows become columns
- `mat_mul`: (mat_mul a b) -> [[f64]]; row-major product
- `mat_vec`: (mat_vec a v) -> [f64]; matrix times column vector
- `mat_inverse`: (mat_inverse a) -> [[f64]]; square, pivoted Gauss-Jordan inverse
- `quat_axis`: (quat_axis axis angle) -> [f64]; unit rotation about nonzero 3D axis in radians
- `quat_euler`: (quat_euler xyz) -> [f64]; radians; apply X then Y then Z
- `quat_from_to`: (quat_from_to from to) -> [f64]; shortest rotation between directions
- `quat_mul`: (quat_mul a b) -> [f64]; Hamilton product xyzw
- `quat_inv`: (quat_inv q) -> [f64]; inverse of nonzero quaternion
- `quat_rotate`: (quat_rotate q v) -> [f64]; rotate 3D vector
- `quat_matrix`: (quat_matrix q) -> [[f64]]; 3x3 rotation matrix
- `quat_slerp`: (quat_slerp a b t) -> [f64]; normalized short arc; 0..1

### Binary

- `bytes_check`: (bytes_check bytes) -> result [i64] str; validate every byte is in 0..255
- `bytes_length`: (bytes_length bytes) -> result i64 str; checked byte count
- `bytes_concat`: (bytes_concat left right) -> result [i64] str; concatenate bytes
- `bytes_slice`: (bytes_slice bytes start count) -> result [i64] str; checked zero-based slice
- `text_to_bytes`: (text_to_bytes text) -> [i64]; UTF-8 encode text
- `bytes_to_text`: (bytes_to_text bytes) -> result str str; require valid UTF-8
- `base64_encode`: (base64_encode bytes) -> result str str; canonical padded RFC 4648 standard alphabet
- `base64_decode`: (base64_decode text) -> result [i64] str; require canonical padded RFC 4648 spelling
- `hex_encode`: (hex_encode bytes) -> result str str; lowercase hexadecimal
- `hex_decode`: (hex_decode text) -> result [i64] str; require even-length lowercase hexadecimal
- `sha256`: (sha256 bytes) -> str; lowercase SHA-256 digest of raw bytes
- `sha256_text`: (sha256_text text) -> str; lowercase SHA-256 digest of UTF-8 bytes
- `sha256_join`: (sha256_join left right) -> str; digest of raw left bytes followed by raw right bytes
- `bytes_equal`: (bytes_equal left right) -> result bool str; bytewise equality
- `bytes_compare`: (bytes_compare left right) -> result i64 str; unsigned lexicographic order -1/0/1
- `bytes_find`: (bytes_find bytes needle) -> result i64 str; first offset or -1
- `bytes_reverse`: (bytes_reverse bytes) -> result [i64] str; reverse byte order
- `bytes_repeat`: (bytes_repeat bytes count) -> result [i64] str; repeat zero or more times
- `bytes_xor`: (bytes_xor left right) -> result [i64] str; XOR equal-length byte arrays
- `bytes_pad`: (bytes_pad bytes target pad_byte) -> result [i64] str; right-pad without truncation

### Wire

- `pack_u16_le`: (pack_u16_le value) -> [i64]; u16 le serialization
- `unpack_u16_le`: (unpack_u16_le bytes offset) -> i64; u16 le read
- `pack_u32_le`: (pack_u32_le value) -> [i64]; u32 le serialization
- `unpack_u32_le`: (unpack_u32_le bytes offset) -> i64; u32 le read
- `pack_i32_le`: (pack_i32_le value) -> [i64]; i32 le serialization
- `unpack_i32_le`: (unpack_i32_le bytes offset) -> i64; i32 le read
- `pack_i64_le`: (pack_i64_le value) -> [i64]; i64 le serialization
- `unpack_i64_le`: (unpack_i64_le bytes offset) -> i64; i64 le read
- `pack_f32_le`: (pack_f32_le values) -> [i64]; f32 le serialization
- `unpack_f32_le`: (unpack_f32_le bytes offset) -> f64; f32 le read
- `pack_f64_le`: (pack_f64_le values) -> [i64]; f64 le serialization
- `unpack_f64_le`: (unpack_f64_le bytes offset) -> f64; f64 le read
- `pack_u16_be`: (pack_u16_be value) -> [i64]; u16 be serialization
- `unpack_u16_be`: (unpack_u16_be bytes offset) -> i64; u16 be read
- `pack_u32_be`: (pack_u32_be value) -> [i64]; u32 be serialization
- `unpack_u32_be`: (unpack_u32_be bytes offset) -> i64; u32 be read
- `pack_i32_be`: (pack_i32_be value) -> [i64]; i32 be serialization
- `unpack_i32_be`: (unpack_i32_be bytes offset) -> i64; i32 be read
- `pack_i64_be`: (pack_i64_be value) -> [i64]; i64 be serialization
- `unpack_i64_be`: (unpack_i64_be bytes offset) -> i64; i64 be read
- `pack_f32_be`: (pack_f32_be values) -> [i64]; f32 be serialization
- `unpack_f32_be`: (unpack_f32_be bytes offset) -> f64; f32 be read
- `pack_f64_be`: (pack_f64_be values) -> [i64]; f64 be serialization
- `unpack_f64_be`: (unpack_f64_be bytes offset) -> f64; f64 be read
- `bytes_join`: (bytes_join parts) -> [i64]; validate and concatenate byte arrays
- `json_members`: (json_members object) -> map str; map field names to encoded JSON values
- `json_elements`: (json_elements array) -> [str]; array of encoded JSON values
- `json_object`: (json_object fields) -> str; assemble validated JSON members
- `json_array`: (json_array elements) -> str; assemble validated JSON array

### Formats

- `xml_decode`: (xml_decode text) -> result str str; bounded XML tree encoded as compact JSON
- `yaml_decode`: (yaml_decode text) -> result str str; bounded flat YAML mapping encoded as compact JSON
- `xml_escape`: (xml_escape text) -> str; XML text and attribute escaping
- `xml_unescape`: (xml_unescape text) -> result str str; decode five predefined XML entities
- `json_pointer`: (json_pointer document pointer) -> result str str; RFC 6901 query returning compact JSON
- `yaml_quote`: (yaml_quote text) -> str; quote text as a YAML string scalar
- `xml_valid`: (xml_valid text) -> bool; XML subset validity check
- `yaml_valid`: (yaml_valid text) -> bool; supported YAML subset validity check
- `json_pointer_exists`: (json_pointer_exists document pointer) -> bool; true iff selection succeeds
- `xml_text_decode`: (xml_text_decode text) -> result str str; predefined XML entity decoding
- `xml_name`: (xml_name text) -> result str str; validate and return an XML name token
- `yaml_parse`: (yaml_parse text) -> result str str; parse supported flat YAML mapping
- `xml_attribute_escape`: (xml_attribute_escape text) -> str; escape XML attribute text
- `xml_entity_decode`: (xml_entity_decode text) -> result str str; decode predefined entities only
- `json_pointer_get`: (json_pointer_get document pointer) -> result str str; RFC 6901 query
- `utf8_valid`: (utf8_valid text) -> bool; validate UTF-8 bytes
- `format_bytes`: (format_bytes text) -> i64; UTF-8 byte length
- `format_input_fits`: (format_input_fits text) -> bool; check parser byte limit
- `yaml_text_escape`: (yaml_text_escape text) -> str; quote text as a YAML string scalar
- `yaml_decode_compact`: (yaml_decode_compact text) -> result str str; supported flat YAML mapping to JSON

### Archive

- `archive_gzip_encode`: (archive_gzip_encode bytes) -> result [i64] str; one gzip member
- `archive_gzip_decode`: (archive_gzip_decode bytes) -> result [i64] str; validate gzip header, DEFLATE, CRC32 and ISIZE
- `archive_zip_create`: (archive_zip_create bytes name) -> result [i64] str; one named file
- `archive_zip_list`: (archive_zip_list bytes) -> result [str] str; safe archive entry names
- `archive_zip_get`: (archive_zip_get bytes name) -> result [i64] str; read a stored or DEFLATE entry in memory

### Stream

- `stream_lines`: (stream_lines carry chunk final) -> result [str] str; incremental UTF-8 LF/CRLF framing, result array is [carry, complete lines]
- `stream_csv_records`: (stream_csv_records carry chunk final) -> result [str] str; quote-aware CSV record framing preserving raw record text

### Host

- `sqlite_query`: (sqlite_query request) -> result str str; optional SQLite CLI, v4 named statement grant only. No SQL or database paths from the caller.
- `fs_read_chunk`: (fs_read_chunk request) -> result str str; v4 CLI chunk_root only. JSON path, offset and bytes. UTF-8 prefix, empty at EOF.

### Console

- `cli_read`: (cli_read count) -> result [i64] str; CLI input, EOF is empty
- `cli_write`: (cli_write bytes) -> i64; CLI output, returns 0 on success
- `cli_print`: (cli_print text) -> i64; CLI text stdout, returns 0 on success
- `cli_error`: (cli_error text) -> i64; CLI text stderr, returns 0 on success
- `asset_read`: (asset_read key) -> result [i64] str; exact key in --server --asset-root snapshot; otherwise denied
