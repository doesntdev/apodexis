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

## Validate

`apodexis_verify` takes complete source: check status, diagnostics and actual passing X tests. It does not run representative `main` inputs. Use `apodexis_run` with source, input and `limits` such as `{"fuel":100000,"max_input_bytes":65536,"max_output_bytes":65536}`. Check execution status **and** application output. Preserve exact source on handoff. For repeated calls compile once, invoke with `artifact_id`, input and limits, release in the same session.

MCP authoring and tests have **no host grants**. Host calls return `err "capability_denied"` except CLI writers (77). Overflow, divide by zero, bad indexes, capacity, fuel, depth, memory and I/O bounds can terminate execution; no catch. Check the exact operation before assuming a result type.
