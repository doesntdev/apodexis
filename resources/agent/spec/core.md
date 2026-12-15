# Apodexis · writing a tool

Use this page first. `apodexis://spec/index` routes to short topics; `apodexis_lookup` takes an exact builtin `name`, `apodexis_find` a goal `query`. Read `apodexis://spec/compact` instead if you need the entire signature list at once. Full references: `apodexis://spec/language`, `apodexis://spec/types`, `apodexis://spec/stdlib`.

## Source

UTF-8. First `M module_name`, declarations at column zero. Exactly two spaces per level, no tabs. One complete statement per line. `;` comment. Simple ASCII names. No commas between arguments, infix, methods, general else, break or continue.

```text
T Name struct    one indented field:Type per line
F f x:T y:U->V   typed params/return; zero params F f->V
X name           source test; A bool asserts
L x expr         new local, infer type, no shadowing
L x:T expr       explicit type when ambiguous
S x expr         rebind, same type
P b expr         append = S b (push b expr)
R expr           return; Z "message" traps
? bool           conditional block
W bool           while block
E x xs           iterate array in order
C variant        exhaustive match; indent arms then bodies
```

Prefix calls `(f x y)` or `(f)` need a statement. `(Point x=3 y=4)` all named fields once. `p.x` `rows[i]` `rows[(+ i 1)].x` attach directly. Arrays `[1 -2 3]`. Strings `"text"` escape `\n \r \t \0 \\ \" \u{E9}`. `_` is an unfinished typed hole.

## Compact alternatives

`F twice x:i64->i64 = (* x 2)`. One leaf inline after ?, E or W: `? flag R 0`, `E n xs += total n`. Updates `+= -= *=` rebind. Match arms `ok n: R n` and `err: R 0`. `(Point :x :y)` supplies same-name fields.
`R [E x xs ? (> x 0) : (* x 2)]` or `L ys:[i64] [E x xs : x]`. Final return `R [fold a 1 x xs : (* a x)]` updates a per x. Optional filter before `:`. Whole return (including = form) or typed array local for projection; fold only a final return. Seed type inferred. Array source evaluated once, filter before projection. `L? n (parse_i64 s) else R 0` binds ok n for following lines, returns on err. Omit fallback to propagate err. Option: `none R 0` instead of `else R 0`, bare `none` propagates. Guard failure accepts R or Z; each guard nests C by two levels (depth limit 64). Shorthands `trim split join starts_with ends_with replace normalize repeat` omit str_; `lower upper` ASCII. Local declarations win. Ambiguous names like slice still require the full builtin name.

## Values

`i64`, finite `f64`, `bool` (true false), `str`, `[T]`, `map T` (str keys), structs, `option T`, `result T E`. No implicit casts, null type, tuples, closures or general enum construction. `L xs:[i64] []`, `L v:option str (none)`. `(some x)` `(none)` `(ok x)` `(err e)` need expected type. Match both `some x`/`none` or `ok x`/`err e` with C. No automatic return.

Immutable updates: `L b (buf T capacity)` local builder. `P b x`, `(count b)`, `(cap b)`, `(finish b)` returns `[T]`. `(with p x=3)` updates a record. `S m (map_put m key value)` writes back. Map keys ordered by UTF-8 bytes.

`+ - * / %` binary matching numeric types; `%` integers, integer division toward zero. `= !=` structural except builders. `< <= > >=` numeric. `(! b)` negates. `& |` eager: guard indexing with `?`. `(# xs)` array/map size or UTF-8 bytes. Zero-based. `(array_get xs i)` returns option. `(cat a b)` joins two strings.

`main` takes zero arguments (JSON null) or one JSON value. Exact fields, maps as objects, no coercion except integer numbers to f64. No direct option/result input (tagged values allowed in typed map payloads). Outputs `{"tag":"ok","value":...}`, `{"tag":"err","error":...}`, `{"tag":"some","value":...}`, `{"tag":"none"}`. Don't wrap plain results.

## Two complete modules (use separately)

```apodexis
M offsets
T Point struct
  x:i64
  y:i64
F main rows:[Point]->[i64]
  R [E p rows ? (> p.x 0) : (- p.x p.y)]
X sample
  A (= (main [(Point x=1 y=4)]) [-3])
```

```apodexis
M reader
F main s:str->i64
  L? n (parse_i64 s) else R 0
  R n
X invalid
  A (= (main "bad") 0)
```

## Validate

`apodexis_verify` takes complete source: check status, diagnostics and actual passing X tests. It does not run representative `main` inputs. Use `apodexis_run` with source, input and `limits` such as `{"fuel":100000,"max_input_bytes":65536,"max_output_bytes":65536}`. Check execution status **and** application output. Preserve exact source on handoff. For repeated calls compile once, invoke with `artifact_id`, input and limits, release in the same session.

MCP authoring and tests have **no host grants**. Host calls return `err "capability_denied"` except CLI writers (77). Overflow, divide by zero, bad indexes, capacity, fuel, depth, memory and I/O bounds can terminate execution; no catch. Check the exact operation before assuming a result type.
