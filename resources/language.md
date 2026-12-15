# Apodexis language: complete implemented authoring reference

This resource, `apodexis://spec/types`, and `apodexis://spec/stdlib` describe the
implemented compiler exposed by this MCP server. Read all three by default.
For a shorter reference, use `apodexis://spec/compact` or select topics via
`apodexis://spec/core` and `apodexis://spec/index`. The
compiler's structured diagnostics decide what is accepted.

## Source grammar and layout

- Begin with exactly one `M module_name` at indentation zero.
- Top-level declarations are `T Name struct`, `T Name enum`,
  `F name parameter:Type ...->ReturnType` (optionally `= expression`), and `X test_name`.
- Use two spaces per block level, never tabs. Blank lines are allowed.
- Keep each declaration, statement, and expression on **one physical line**;
  parentheses do not enable multiline continuation. Long lines are valid.
- There are no braces, commas between arguments,
  statement separators, infix arithmetic, expression statements, or implicit returns.
  A semicolon starts a comment outside strings.
  There is no `B` statement for loop-breaking; top-level B metadata is separate.
- `filter` takes the static name of a unary boolean function as its second
  argument. `sort_by`, `group_by` and `index_by` take a literal field name.
  Neither form introduces general function values or reflection.
- Use simple ASCII names, distinct functions/types/test names, and descriptive
  locals. Functions and types may refer to declarations elsewhere in the module.
- Every function has an explicit return type. A zero-argument header is
  `F main->i64`; a zero-argument call is `(main)`.
- `build --cli` requires `F main args:[str]->i64` and uses raw standard streams. See `docs/stdlib/native-applications.md`.
- By default `main` is the JSON entrypoint: zero or one parameter, with supported JSON input
  types. Helpers can take multiple parameters. Tests invoke helpers directly.
- `B` benchmark metadata is parsed but is not executable program behavior.

## Every executable statement

| Form | Meaning |
| --- | --- |
| `L name:Type expression` | Declare an explicitly typed local. |
| `L name expression` | Declare a local with inferred type. |
| `S name expression` | Replace an existing binding, preserving its type. |
| `P builder expression` | Append one item and write the updated builder back to that binding. |
| `R expression` | Return a function value immediately. |
| `? condition` | Execute a nested block if a bool condition is true. |
| `W condition` | Repeat a nested block while a bool condition is true. |
| `E item array_expression` | Iterate array values, binding each element. |
| `C variant_expression` | Match an option/result/enum using exhaustive arms. |
| `A bool_expression` | Assert true; false produces an assertion failure. |
| `Z "message"` | Produce a runtime trap, not a result/error variant. |

Standalone calls are not statements. In particular, `(push out value)` on its
own line is invalid; use `P out value`. It is exactly one
`S out (push out value)` statement, not in-place mutation of builder aliases.
The target is one existing bare builder name, not a field or indexed value.
The item is evaluated eagerly before the same capacity check as `push`.
Likewise `L temporary (helper input)` binds a helper's result. There is no discard
statement, general if/else, `elif`, `break`, `continue`, or ternary.
For conditional return use `? condition` with a nested `R`, then a following `R`
for the other path. A `?` can contain any number of statements. An empty block
is legal but never substitutes for a required result.

Bindings are block-scoped; update an outer binding with `S` rather than declaring
it inside a block when it must survive the block. A new local, loop variable or
case payload cannot shadow an active outer local or parameter. Fresh sibling
scopes may reuse a name after the previous scope has ended. Conditions must be
bool. `E` iterates values, not numeric indices;
use an i64 local and a `W` loop when an index is needed. Always update the index
inside its loop. The checker rejects statically missing returns; ensure every
actual function path returns or deliberately traps.

## Compact forms (optional, same checked prefix canonical expansion)

- `F twice x:i64->i64 = (* x 2)` is a whole function. `? condition R value`, `E x xs P out x` and `W cond S x next` take one inline leaf statement instead of an indented block. Match arms may use `ok x: R x` and `err: R 0` on separate arm lines. No general else or implicit return.
- `R [E x xs : (* x 2)]` maps to an array. Filter before mapping: `R [E x xs ? (> x 0) : x]`. Use only as an array function's entire return (including `= ...`) or a typed local `L ys:[i64] [E x xs : x]`. The array expression is evaluated once, in order. Output item type comes from the declared array type. No nested comprehensions.
- `R [fold acc 0 x xs : (+ acc x)]` returns a left fold. Optional `? condition` before `:` skips updates. Use only as final return or function body. The seed must infer its type. Introduce fresh names. Prefer `sum` for simple sums.
- `L? n (parse_i64 s) else R 0` binds an ok payload for the remaining lines at the same indentation. Error returns 0. Omit `else R 0` to propagate `err` from a compatible result function. For options use `L? x (array_get xs 0) none R 0` or end with `none` to propagate absence. Fallback is one R or Z. Each guard nests a case two levels; compiler depth bounds still apply.
- `+= n x`, `-= n x`, `*= n x` rebind one existing local with checked arithmetic. `(Point :x :y)` means `(Point x=x y=y)`; mix with named fields. Never assign fields in place.
- Callable short names `trim split join starts_with ends_with replace normalize repeat` omit `str_`; `lower upper` mean `str_lower_ascii str_upper_ascii`. Same arguments. User declarations win. Exact lookup returns the canonical operation. No inferred aliases for other builtins.

## Expression grammar

Literals are `true`, `false`, signed i64 integers, decimal f64 literals such as
`1.5`, quoted strings, and array literals `[expression expression ...]`.
A variable name is an expression. `_` is a typed hole for diagnostics and repair
suggestions, never a runnable finished value. There is no null/unit literal.

A call is `(head argument argument ...)`. Arithmetic and ordinary calls remain
prefix: `(+ a b)`, `(& (= a b) (! done))`.

Use postfix reads for data access: `row.id`, `rows[index]`,
`input.detail.values[0]`, or `(fetch rows)[(index)].id`. Chains read left to right;
base/index expressions execute once. Attach the suffix directly to its base,
and the field directly to its dot. Index brackets contain exactly one expression,
which may contain inner whitespace: `rows[(+ index 1)]`. Separate array elements
and call arguments with whitespace; adjacent brackets attach as an index suffix.
Reads retain declared-field checks and array bounds checks. This does not add
methods, dynamic properties, string indexing or field/element assignment.
Prefix `(. row id)` and `(@ rows index)` remain accepted. `fmt` emits the existing
prefix canonical form, so both spellings have one canonical source/hash and old
canonical `apx1` identities are unchanged. Format/repair output may be longer
than the compact authoring source. Removing an explicit local annotation is a
source edit and can change the hash even when execution remains the same.
Equality is `(= left right)`, not `==`. Boolean conjunction/disjunction are `&`
and `|`, not `and`/`or`. They evaluate both operands: do not use them to guard an
unsafe index. First use a `?` or `W` to prove an index is in bounds, then call `@`.

User functions require positional arguments in declared order: `(add 2 3)`.
Named arguments are reserved for struct constructors; `(add left=2 right=3)` is
rejected with `N104`. Builtins use positional arguments; `buf`, `map`, and
`json_decode` and `json_decode_fields` take a concrete type marker first, not a runtime expression. Struct
constructors require every field exactly once as named arguments: `(Point x=2 y=3)`. Field reads use `point.x`, or the canonical
`(. point x)` where `x` is the declared field name. There is no array/struct
element assignment: construct a new value.

Strings support escaped quote, backslash, `\n`, `\r`, `\t`, `\0`, and
`\u{HEX}` Unicode scalar escapes. Do not assume JSON's `\uXXXX` escape is source
syntax. When putting source into a tool argument, let the JSON encoder escape
source newlines/quotes/backslashes; the decoded source must contain real lines.

## Local annotations

Prefer `L total 0`, `L seen false`, `L label "ok"`, and
`L out (buf i64 (# values))` when the initializer determines the type.
Keep parameter/return and declared struct-field types explicit. Keep local
annotations for ambiguous empty arrays and option/result constructors, such as
`L empty:[str] []` and `L found:option Row (none)`. Keep `buf`'s element type;
`(buf (# values))` is not supported. No implicit numeric conversion is added.

## Complete programs: locals, control flow, functions, and tests

```apodexis
M accumulate

F sum values:[i64]->i64
  L total 0
  E value values
    S total (+ total value)
  R total

F main input:[i64]->i64
  R (sum input)

X empty
  A (= (sum []) 0)

X mixed
  A (= (sum [3 -1 5]) 7)
```

```apodexis
M counting

F nonnegative value:i64->i64
  ? (< value 0)
    R 0
  R value

F main input:i64->i64
  L index 0
  L total 0
  W (< index (nonnegative input))
    S total (+ total index)
    S index (+ index 1)
  R total

X cases
  A (= (main -2) 0)
  A (= (main 0) 0)
  A (= (main 4) 6)
```

## MCP authoring workflow and exact success conditions

1. Discover `apodexis_capabilities`; read the language, types and standard library
   references unless using a shorter option. Resource reads are MCP `resources/read` operations, not
   filesystem reads. Clients exposing only function tools can bridge this
   operation as a resource-reading tool; its URI must be a discovered resource.
2. Write a complete module, including useful `X` assertions for normal, empty,
   and boundary cases. Send the entire source string to `apodexis_verify`.
3. Verification returns format, check/repairs, and declared-test results. A
   top-level `status: "ok"` is the verification verdict; checking alone does not
   prove behavior. Inspect nested diagnostics and failing tests on errors.
4. Correct the source yourself or explicitly select compiler-issued repairs
   using `apodexis_apply_repairs`. Use the returned exact `source_text_hash` as
   the precondition, pass repair objects unchanged, and opt into suggestive
   repairs deliberately. After any edit, verify the exact final source again.
5. `apodexis_explain` shows the entrypoint contract. `apodexis_pseudocode` renders
   checked source for review; it does not replace compilation or execution.
6. Call `apodexis_run` with `source`, JSON `input`, and explicit `limits`, e.g.
   `{"fuel":100000,"max_input_bytes":1048576,"max_output_bytes":1048576}`.
   For no-parameter main pass JSON null as the absent input. Inspect both
   `status` and `output`. Malformed typed input is an ABI error, not empty data.
7. A program is finished only when final verification and representative runs
   succeed. Supply the same exact final source you tested, without fences or
   pseudocode. Do not assert that tests ran when no tool executed them.

## Reusable native tools over MCP

For repeated inputs after verification, call `apodexis_compile` with exactly
`{"source": <complete UTF-8 source>}`. For imports first bundle inline modules,
then compile the returned assembled source. Compilation checks declared tests
but does not execute them; use `apodexis_test` or `apodexis_verify` for that.

On compile success retain `artifact_id` and inspect the complete returned
entrypoint `contract`, source identities, `program_sha256`, `toolchain` and
`stored_bytes`. Invoke with exactly `artifact_id`, JSON `input` and the same
three-field `limits` used by `apodexis_run`. Each invoke starts a fresh restricted
native worker without source rechecking/building or result memoization. Its
execution-record schema and fuel/output/error semantics are unchanged. No host
policy or uploaded executable is accepted.

Call `apodexis_release` with exactly `artifact_id` when finished. Handles are
opaque `apxa1:` plus 32 lowercase hex characters and valid only in their originating
session. Unknown/released/foreign handles fail with A203, not silent success;
malformed IDs/arguments are invalid JSON-RPC requests. Calls without a request ID
have no lifecycle/execution effects. The default sealed-memfd store allows 8
artifacts / 64 MiB of ELF plus owned metadata; A204 rejects excess admission
without disturbing live handles, and A205 reports storage/publication failures.
EOF and controlled shutdown clear all entries. Actual operator-configured limits
are in `apodexis_capabilities.compiled_artifacts`; models cannot set storage limits.
See the catalog's strict compile/invoke/release schemas and the
[compiled tools guide](../docs/compiled-artifacts.md) for exact fields and startup
settings. CLI operations, language syntax, host denial and source-test APIs remain
unchanged.

## Modules and imports

Use `I alias "module_key"` at top level, `V symbol` to export a function or type,
and `alias::symbol` in call heads and type positions. For example:

```text
M application
I math "arithmetic"
F main value:i64->i64
  R (math::double value)
```

The imported module starts with `M arithmetic`, exports `double` with `V double`,
and declares the function normally. Private declarations remain usable within
that module, not through its import alias. Import cycles, missing modules,
invalid keys, conflicting names and private lookups are rejected. Keys are simple
ASCII identifiers, not paths. The `__apx_` namespace is reserved in module bundles.

CLI commands resolve `<module_key>.apx` beside the entry file. `bundle` returns a
single-module source containing every selected dependency and imported test. MCP
clients call `apodexis_bundle` with `source` and a `modules` object of inline sources,
then pass the returned `source` to the existing check/verify/run tools. No source
path, package download or host grant is accepted through that tool. Canonical
bundle identity includes the selected dependency code; subsequent compiler spans
and safe whole-source repairs refer to the assembled source, not original files.

## Pure library and explicit host effects

Strings have Unicode-scalar operations and strict numeric conversions. `map T`
is a typed string-keyed immutable map. Array updates return new values; use
`(with record field=value ...)` for typed immutable record updates. Neither form
changes old aliases. See the complete builtin signatures in the stdlib resource.

Host operations are `fs_read`, `fs_write`, `env_get`, `clock_ms`, `random_hex`,
`http_get`, `http_request`, `pqc_seal`, `pqc_open`, `fs_read_chunk` and `sqlite_query`. They return typed results,
not ambient access. By default all return
`(err "capability_denied")`. CLI `run --capabilities policy.json` activates an
operator-owned policy. A separate `serve --manifest` mode can bind fixed policies
to reviewed named tools; callers cannot submit grants. Tests, verify and default
authoring MCP calls stay ungranted. Serving mode denies application-key operations.
See [tool serving](../docs/tool-serving.md) for the operator boundary.
A trusted native broker enforces each request; the compiled worker cannot open
files, use sockets or spawn processes directly. Host observations/effects are
not deterministic; pure computation and default-denied execution remain so.
Application encryption uses an optional helper and named v3 operator key grants.
Key generation is operator CLI only, not a builtin/MCP tool. Read the stdlib and
[post-quantum guide](../docs/post-quantum.md), rather than putting keys in source.

`sort` and `sort_by` are stable. Read-only SQLite uses operator-named queries
in an optional CLI profile. There are no closures, general function values,
arbitrary host commands, HTTP listeners or automatic package registry.
Use native modules, typed values and the published catalog rather than inventing
unsupported names.
