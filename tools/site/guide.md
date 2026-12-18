# index | Start here | Language specification

Apodexis is a typed, compiled language for writing native programs and tools that AI agents can call. This guide describes the experimental 0.1.11 language kernel.

## How to read a program

Start at `F main`. Read the type before the arrow as the input and the type after it as the output. Look for `=` followed by one expression, or follow the indented statements to `R`, the return statement. An `X` block shows what the author expects to happen.

```apx
M increment

F main n:i64->i64
  R (+ n 1)

X next
  A (= (main 41) 42)
```

`(+ n 1)` adds one to `n`. The test calls `main` with 41 and checks that the result equals 42. Change the addition to subtraction and the code still has the right type, but the test fails.

## Choose a route

- **New to Apodexis?** [Build and run your first program](first-program.html), then look up the [statement letters](syntax.html#statement-key).
- **Writing less code?** Try a [filtered projection, fold or guarded binding](compact.html).
- **Transforming JSON?** Start with the [input contract](json.html), then combine [records](records.html) and [arrays](arrays.html).
- **Writing a command or service?** Compare [native build profiles](native.html) and [host permissions](effects.html).
- **Building an agent tool?** Start with [diagnostics and tests](testing.html), then [compile and reuse a tool](agents.html).
- **Looking up a function?** Browse the [standard library](library.html) or search by name, for example `array_get`.

## Scope and authority

This is a reader’s guide to the implemented language, not a promise of future compatibility. Examples marked Apodexis are complete modules. The [compiler references](https://github.com/doesntdev/apodexis/blob/main/docs/specification.md) describe the detailed contracts. For a particular installation, check the local compiler diagnostics and advertised capabilities.

# first-program | Start here | Your first program

Write a greeting, run its test and give it a different name as input. The same file works in the browser playground and with the native compiler.

## Playground

Open [hello.apx](/?example=hello#playground). Replace `"World"` in the JSON input with `"Ada"`, including the quotes, then choose **Run**. The output becomes `"Hello, Ada!"`. You can also press Ctrl or Command + Enter in either editor.

@hello

`M` names the module. `F` declares a function. `greet` uses `=` to return one expression. `cat` joins two strings. `main` calls the helper, appends the exclamation mark and returns the result with `R`. `X` introduces a test. `A` checks a condition and stops execution if it is false.

Change the exclamation mark in the function to a period without changing the test. Notice the failed assertion. Fix the test or use the reset arrow to restore the original file and input. Drafts last until you reload or leave the page.

The playground is a small JavaScript interpreter for these examples, **not the native compiler**. It follows executed paths rather than checking every branch. Use one typed parameter, flat lists and safe integers. Try [compact syntax](compact.html): expression functions, inline guards, checked updates, projections, folds, short string calls and early returns with `parse_i64` or `array_get`. Native-only features include structs, full variant matching, automatic error propagation and host operations. The demo limits source to 4,096 characters, JSON input to 2,048 and lists to 256 items. It has no file or network operations. For full syntax, type checking, resource policy and diagnostics, use the compiler.

## Build on Linux

Use Linux x86-64 with glibc, Git, a C99 compiler, GNU Make, the platform development headers, assembler and linker. On Debian or Ubuntu, the build packages are `build-essential` and `binutils`. The source includes QBE. You do not need Python, Rust or Node to build the compiler.

```sh
git clone https://github.com/doesntdev/apodexis.git
cd apodexis
make
```

## Run the greeting

From the repository root, save the example as `greeting.apx`. The repository’s own `examples/hello.apx` is a different, zero-argument program. The `--input` option takes a **file path**, not inline JSON.

```sh
printf '%s\n' '"Ada"' > greeting.json
bin/apodexis verify greeting.apx --json
bin/apodexis run greeting.apx --input greeting.json --json
```

Inspect `test.tests` in the verification response. In the run response, look for `status` equal to `ok` and `output` equal to `"Hello, Ada!"`. Next, try [a reusable helper](functions.html) or [build a standalone binary](native.html).

# syntax | Language | Syntax and layout

An Apodexis source file is a UTF-8 module. Indentation defines blocks. The first word of each statement tells you what it does.

## Source layout

Start with `M module_name` at column zero. Use simple ASCII names. Add exactly **two spaces** per nested block, never tabs. A statement and its entire expression occupy one physical line. Blank lines separate ideas. Outside strings, `;` begins a comment through the end of the line.

```apx
M shipping

F main weight:i64->i64
  ; Small parcels ship free.
  ? (<= weight 5)
    R 0
  R 4

X boundary
  A (= (main 5) 0)
  A (= (main 6) 4)
```

## Statement key

| Form | Read it as |
| --- | --- |
| `M name` | Name the module. |
| `I alias "key"` / `V name` | Import a module / export a declaration. |
| `T Name struct` | Define a record, one field per line. |
| `F name x:T->U` | Define a function from T to U. |
| `X name` / `A condition` | Start a test / assert a boolean. |
| `L x value` / `S x value` | Bind a new local / update an existing binding. |
| `P items value` | Append to a local builder and retain the change. |
| `R value` | Return immediately. |
| `? condition` / `W condition` | Run a block once if true / repeat while true. |
| `E item items` | Visit each array element in order. |
| `C value` | Match all variants of an option or result. |
| `Z "message"` | Stop with a trap. |

`B` at top level is benchmark metadata, not a break statement. The grammar recognizes enum declarations, but it does not provide general construction of user enum values. Use [options and results](variants.html) for tagged alternatives.

## Expression grammar

Calls put the operation first: `(+ a b)` means a plus b. Nest expressions to specify order: `(* (+ a b) c)`. Whitespace separates arguments. No commas or standalone expression statements. A colon can introduce a single inline match arm body, not a general block. See [compact syntax](compact.html) for expression functions and short statements.

```text
call      = "(" name { argument } ")"
array     = "[" { expression } "]"
field     = expression "." name
index     = expression "[" expression "]"
```

This is reading notation, not the full parser. Attach suffixes directly: `rows[(+ i 1)].price`. A space before `[` instead starts a separate array. See [functions](functions.html) and [record construction](records.html).

# compact | Language | Compact syntax

Write a function that filters and doubles numbers in one line, then compare it with the equivalent loop. Both forms keep the same arithmetic checks.

## Map and filter

@double

The `=` after the return type lets you write the function body as one expression instead of an indented `R` statement. Read the brackets from left to right: `E n xs` visits each number, `? (> n 0)` keeps only positive numbers, and `: (* n 2)` doubles each one you keep.

With the playground input `[1,-3,4,0,6]`, the result is `[2,8,12]`. Change `-3` to `3` and run it again to get `[2,6,8,12]`. The compiler evaluates the input once and checks the filter before multiplying. Drop `? (> n 0)` to double every number.

Here is the ordinary loop for the same transformation:

```apx
M double_loop
F main xs:[i64]->[i64]
  L out (buf i64 (# xs))
  E n xs
    ? (> n 0)
      P out (* n 2)
  R (finish out)
X mixed
  A (= (main [3 -1 2]) [6 4])
```

A projection must be the entire array return, an expression function’s body or a typed local initializer such as `L ys:[i64] [E x xs : (* x 2)]`. The destination supplies the item type. To sort the result, bind the list first and then `R (sort ys)`. The browser supports the return forms, not typed locals or builders.

## Fold a list

@positives

This fold returns a total instead of a list. The accumulator `t` starts at zero and `(+ t n)` adds each positive number to it. If none qualify, the result is the starting value, zero. Use a fold as the whole body after `=` or as the final `R` in a block. Use fresh names and a seed with an inferable type. For a plain sum use the native [sum operation](library-collections.html#fn-sum).

## Guard a binding

@parse

`L?` unpacks a successful result and gives the rest of the block the name `n`. Here an error returns zero. For options, write `L? n (array_get xs 0) none R 0`. Both examples are supported in the browser. Neither form catches a runtime trap.

The native compiler also supports `Z` as a fallback. Omit the `else` clause to propagate a result error or write a bare `none` to propagate absence. The enclosing function must return a compatible variant. Each guard expands to a [match](variants.html) and uses two levels of nesting. Use a full match if the error payload matters.

```apx
M next_number
F main s:str->result i64 str
  L? n (parse_i64 s)
  R (ok (+ n 1))
X increment
  A (= (main "41") (ok 42))
```

## Short statements and field names

| Write | Meaning |
| --- | --- |
| `F twice x:i64->i64 = (* x 2)` | A whole function with a single return. |
| `? (< n 0) R 0` | Return immediately on a negative number. |
| `E n xs += total n` | Visit every item and update a local. |
| `+= n x`, `-= n x`, `*= n x` | Rebind a local with the checked binary operation. |
| `ok n: R n` | One inline statement in a native match arm. |
| `(Point :x :y)` | Supply the fields `x=x` and `y=y` in a native constructor. |

Use an indented block for several statements. Inline `W` loops and match arms, field shorthand and user-defined records are native-only in this guide. Updates rebind a local; an earlier alias keeps its old value.

## String aliases

An alias calls the existing operation with the same parameters and failure behavior. A function or record declared under the short name wins. If in doubt, use the full name.

| Short name | Operation |
| --- | --- |
| `trim` | [`str_trim`](library-text.html#fn-str_trim) |
| `split` | [`str_split`](library-text.html#fn-str_split) |
| `join` | [`str_join`](library-text.html#fn-str_join) |
| `starts_with` | [`str_starts_with`](library-text.html#fn-str_starts_with) |
| `ends_with` | [`str_ends_with`](library-text.html#fn-str_ends_with) |
| `replace` | [`str_replace`](library-text.html#fn-str_replace) |
| `normalize` | [`str_normalize`](library-text.html#fn-str_normalize) |
| `lower` | [`str_lower_ascii`](library-text.html#fn-str_lower_ascii) |
| `upper` | [`str_upper_ascii`](library-text.html#fn-str_upper_ascii) |
| `repeat` | [`str_repeat`](library-text.html#fn-str_repeat) |

## Verify the expansion

```sh
bin/apodexis verify examples/compact_pipeline.apx --json
bin/apodexis fmt examples/compact_pipeline.apx
```

The [complete example](https://github.com/doesntdev/apodexis/blob/main/examples/compact_pipeline.apx) combines a guarded decode, projection, fold and named fields. Formatting expands shorthand and can introduce fresh local names. Keep the authored file for editing. A shorter source does not mean fewer runtime checks or a faster binary.

The optional [profiler](https://github.com/doesntdev/apodexis/blob/main/tools/token_profile.py) counts source tokens and the JSON submission separately. To measure the difference for your own code, pass it both the compact file and its formatted expansion. These counts are estimates. For a complete application, compare the [configuration checker in Apodexis, Python and Java](https://github.com/doesntdev/apodexis/blob/main/benchmarks/config_batch/README.md).

# functions | Language | Functions and bindings

A function’s parameter and return types are explicit. Local types can usually be inferred. Use small named helpers to make nested calls easier to read.

## Declarations and calls

@square

The `=` introduces a single return expression. `square_of` has one `i64` parameter and returns an `i64`. Its caller supplies arguments by position. A helper can take several parameters: `F add x:i64 y:i64->i64` is called as `(add 2 3)`. A zero-argument function uses `F answer->i64` and `(answer)`.

A normal JSON program exposes one `main` with zero or one parameter. Group multiple inputs in a [struct](records.html). Helpers need not follow the entrypoint restriction. Every function path must return a value or deliberately trap. There are no closures or general function values.

## Local names

`L count 0` creates a binding and infers its type. `L count:i64 0` is explicit. Use annotations where the value is ambiguous: `L labels:[str] []` or `L owner:option str (none)`. Without an expected type, an empty list does not tell the compiler its element type.

`S count (+ count 1)` (or `+= count 1`) rebinds the name to a new value of the same type. You cannot assign a string to an integer name or shadow an active local. An older alias keeps its original value. See [value updates](records.html#updates).

## Calls versus statements

`(square_of n)` computes a value. Use `R (square_of n)` to return it or `L area (square_of n)` to keep it. A line containing only the call is not a statement. For sharing helpers across files, see [modules](modules.html).

# types | Language | Types and operators

There are four scalar types. A condition must be a boolean. The compiler does not silently convert numbers, strings or truthy values.

## Scalar types

| Type | Example | Contract |
| --- | --- | --- |
| `i64` | `-42` | Signed 64-bit integer with checked arithmetic. |
| `f64` | `1.5` | Finite floating-point number. |
| `bool` | `true` | Either true or false. |
| `str` | `"tea"` | UTF-8 text. |

The compound forms include `[T]`, `map T`, named records, `option T`, `result T E` and local `builder T` values. They nest: `result [Point] str` means a list of points or a string error. The letters stand for concrete types, not user-defined generics. There is no null or unit type.

## Arithmetic

`+`, `-`, `*` and `/` take two numbers of the same type. `%` is integer remainder. Integer division truncates toward zero. Division by zero and integer overflow trap. Use `(f64 n)` or `(i64 n)` for explicit conversions.

```apx
M halves
F main n:i64->f64
  R (/ (f64 n) 2.0)
X odd
  A (= (main 3) 1.5)
```

## Comparisons and logic

`=` and `!=` compare matching non-builder values structurally. `<`, `<=`, `>` and `>=` compare numbers. `(! flag)` negates a boolean. Both `&` and `|` evaluate **both operands**. They cannot guard an unsafe access. Use a [conditional](control-flow.html) or [safe lookup](variants.html#options).

# control-flow | Language | Conditions and loops

Use a guard to return early, an element loop to traverse a list, or a while loop when the next step depends on the current state.

## Visit each item

@positives

This [fold](compact.html#fold-a-list) visits each number once. `?` selects positive numbers and `(+ t n)` updates the running total. An empty list gives the initial `0`. The equivalent loop uses `E n values` with the indented line `? (> n 0) += total n` after binding `L total 0`.

## Guard a read

There is no general `if`/`else`. Return from the exceptional case, then write the ordinary case at the original indentation. This avoids reading past the end of an empty list.

```apx
M first
F main values:[i64]->i64
  ? (= (# values) 0)
    R 0
  R values[0]
X empty
  A (= (main []) 0)
```

## Compact native programs

A short form can express the same program without spelling out a builder and its capacity. The compiler expands these forms into ordinary checked statements. Try [double.apx](/?example=double#playground) or [parse.apx](/?example=parse#playground) in the playground. See [compact syntax](compact.html) for native-only forms and expansion rules.

```apx
M invoices
F main amounts:[i64]->[i64] = [E n amounts ? (> n 0) : (* n 2)]
F product xs:[i64]->i64 = [fold acc 1 x xs : (* acc x)]
X sample
  A (= (main [3 -1 2]) [6 4])
  A (= (product [3 4]) 12)
```

In `main`, read the expression as “for each n in amounts, if n is positive, emit twice n.” The input is evaluated once. The filter runs before the output expression. The product starts with 1 and replaces the accumulator once per item. An empty list returns 1. Add `? condition` before the colon in a fold to skip an update. Use a fold as the last return of a block. Use an array projection for a whole array return or an explicitly typed array local.

```apx
M quantity
F main text:str->i64
  L? n (parse_i64 (trim text)) else R 0
  ? (< n 0) R 0
  R n
X bad
  A (= (main "oops") 0)
  A (= (main " 4 ") 4)
```

`L?` places the rest of the block inside the successful arm. Omit the fallback to propagate the error from a compatible result-returning function. Use `none` instead of `else` for an option. A bare `none` propagates absence. Use a full [match](variants.html) if you need to inspect the failure payload. The expanded case counts against the nesting limit.

An inline guard or loop accepts one simple statement. A match arm uses a colon: `ok n: R n`. Write `+= total n`, `-= total n` or `*= total n` for checked updates. A constructor can use `:name` for `name=name`. The aliases `trim`, `split`, `join`, `replace`, `normalize`, `repeat`, `starts_with` and `ends_with` omit the `str_` prefix. `lower` and `upper` perform ASCII conversion only. A declaration with the short name takes precedence. See the [complete native example](https://github.com/doesntdev/apodexis/blob/main/examples/compact_pipeline.apx).

## Repeat while true

`W` checks its boolean before each iteration. There is no `break` or `continue`: update the condition, use a nested guard or return. Unbounded loops can exhaust a configured [fuel limit](effects.html#limits).

```apx
M countdown
F main n:i64->i64
  L left n
  W (> left 0)
    S left (- left 1)
  R left
X three
  A (= (main 3) 0)
```

# text | Values | Strings and Unicode

Strings are UTF-8. Decide whether a length means bytes or Unicode scalar values before using it as an offset.

## Joining and splitting

@slug

`trim` is the short name of `str_trim`. It removes surrounding ASCII whitespace. `split` (`str_split`) uses a literal separator, not a pattern. The empty separator traps. `join` (`str_join`) places its second argument between items. This example preserves repeated spaces as repeated hyphens. `lower` converts ASCII letters only. See [all ten aliases](compact.html#string-aliases).

## Counting text

```apx
M lengths
F main word:str->[i64]
  R [(# word) (str_count word)]
X accent
  A (= (main "é") [2 1])
```

`#` counts UTF-8 bytes. `str_count` counts Unicode scalars, not visible grapheme clusters. `str_slice` takes a start and count in scalars. Use `str_char` for a scalar rather than array indexing. See [text operations](library-text.html).

## String literals

Double quotes delimit text. Escapes include `\n`, `\r`, `\t`, `\0`, `\\`, `\"` and `\u{E9}`. A semicolon inside a string is just text. Join two strings with `cat`; format an integer with `str_i64` before joining it.

# arrays | Values | Arrays and builders

An array stores values of one type. Use a collection operation for a common transformation or a local builder when you need to decide which elements to keep.

## Transform a list

@unique

`unique` keeps the first occurrence of each value. `sort` returns a stable ascending result. Neither call changes the original. For `[4,2,4,1,3,2]`, the result is `[1,2,3,4]`.

## Filter and map

Use a [projection](compact.html#map-and-filter) to filter and transform an array in order. Use a builder for multiple outputs per item or conditional accumulation across statements.

## Indexing

`(# values)` is the size. Indices start at zero. `values[i]` and `(@ values i)` both trap outside the bounds. `(array_get values i)` instead returns an [option](variants.html#options). To change one item, retain the result of `array_set`. An array literal uses spaces, but a JSON input uses commas.

## Builders

```apx
M double_values
F main values:[i64]->[i64]
  L out (buf i64 (# values))
  E value values
    P out (* value 2)
  R (finish out)
X signed
  A (= (main [1 -2 0]) [2 -4 0])
```

`buf` fixes the item type and capacity. Here each input produces exactly one output, so the input size suffices. `P out x` means `S out (push out x)`. `count` reads used length and `cap` reads capacity. Appending past capacity traps. Builders stay local: `finish` turns the result into an ordinary array.

# records | Values | Structs and maps

Choose a struct when you know the field names at compile time. Choose a map when the keys come from data and all values have one type.

## Named fields

```apx
M quote
T Item struct
  price:i64
  quantity:i64
F main item:Item->i64
  R (* item.price item.quantity)
X pair
  A (= (main (Item quantity=2 price=15)) 30)
```

Every field appears exactly once in a constructor. The order can change. Field reads use `item.price` or `(. item price)`. You can nest records and arrays, but recursive by-value type cycles are rejected. See [exact JSON input](json.html#input).

## Same-name fields

When a local and field share a name, `:price` means `price=price`. You can combine shorthand and explicit values: `(Item :price quantity=2)`. Every field is still required exactly once.

## Updates

`L sale (with item price=10)` constructs a new item with the old quantity. The original `item` does not change. There is no `item.price = 10` statement. Use `S item (with item price=10)` on a local binding if you need the new value under the old name.

## String keys

```apx
M stock
F main fruit:str->map i64
  L counts (map i64)
  S counts (map_put counts fruit 1)
  R counts
X plum
  A (= (map_get (main "plum") "plum") (some 1))
```

Map keys are strings. `map_put` returns an updated map. `map_get` returns an option, so a missing entry is distinct from a stored zero. `map_keys` enumerates in UTF-8 byte order, not insertion order. See [collection operations](library-collections.html).

# variants | Values | Options and results

Use an option when a value may be absent. Use a result when the caller should know why an operation failed. Neither type silently returns from the caller.

## Options

`option T` has two forms: `(some value)` and `(none)`. Match both with `C`. Each arm adds one indentation level and its body adds one more.

```apx
M initial
F main names:[str]->str
  C (array_get names 0)
    some name
      R name
    none
      R "Guest"
X empty
  A (= (main []) "Guest")
```

## Early returns

Use a [guarded binding](compact.html#guard-a-binding) for one fallback or propagation. Keep `C` to inspect a failure payload or perform more work in both branches.

## Results

`result T E` contains either `(ok value)` or `(err reason)`. The expected type must identify both sides. Use a return type or a local annotation such as `L answer:result i64 str (ok 42)`.

```apx
M reader
F main text:str->i64
  C (parse_i64 text)
    ok n
      R n
    err reason
      R 0
X invalid
  A (= (main "bad") 0)
```

The fallback to zero is an application choice. Return the original result instead if a caller needs to distinguish invalid input from `"0"`. Each variant must appear once. The bound payload exists only inside its arm. An `err` is ordinary data. A [trap](effects.html#traps) cannot be matched.

# json | Interfaces | JSON input and output

The default entrypoint accepts one JSON document. Its type is a contract, not a hint. Validation happens before the function runs.

## Input

A zero-parameter `main` accepts no input or JSON `null`. A one-parameter `main` accepts a value matching its declared type. Numeric strings do not become numbers, booleans are not integers, and a typed parameter does not accept null. An integer JSON number can supply a finite `f64`.

For the [Item example](records.html#named-fields), pass this object:

```json
{"price":15,"quantity":2}
```

Missing or additional fields fail validation. `[Item]` accepts an array of those objects. `map i64` accepts an object with arbitrary string keys and integer values. Direct option, result, user-enum and builder inputs are unsupported. Tagged options and results can appear inside typed map payloads.

## Output

The CLI execution record includes `status` and, on success, `output`. In the example above the output is `30`, not a quoted string. Arrays, maps and records encode as JSON arrays and objects. Variants use tags:

| Apodexis value | JSON output |
| --- | --- |
| `(some 3)` | `{"tag":"some","value":3}` |
| `(none)` | `{"tag":"none"}` |
| `(ok 3)` | `{"tag":"ok","value":3}` |
| `(err "bad")` | `{"tag":"err","error":"bad"}` |

A successful execution can return an error variant. Check **both** the execution status and the application value.

## Decode inside a program

`(json_decode T text)` parses one complete string into `result T str`. Supply a concrete input-eligible type, not a runtime schema or an untyped JSON value. The decoder reports document errors as values. This is different from malformed entrypoint input, which never reaches `main`. See the [JSON contract](https://github.com/doesntdev/apodexis/blob/main/resources/types.md).

# modules | Interfaces | Modules and imports

A source file declares one module. Export the symbols another file should see, and import by a short key rather than by a filesystem path.

## Export a helper

Save this dependency as `arithmetic.apx`. `V` exports `double`. Other functions and types stay private unless exported.

```apx
M arithmetic
V double
F double n:i64->i64
  R (* n 2)
X pair
  A (= (double 2) 4)
```

## Import by key

Save this file as `application.apx` beside the first. The local alias is `math`. The key `arithmetic` selects the file. Use `::` for imported function and type names.

```apx
M application
I math "arithmetic"
F main n:i64->i64
  R (math::double n)
X six
  A (= (main 3) 6)
```

```sh
bin/apodexis verify application.apx --json
bin/apodexis bundle application.apx --json
```

## Bundles

The CLI resolves sibling `.apx` files. Keys are simple ASCII identifiers. Cycles, missing modules, private lookups and conflicting declarations are errors. The `__apx_` namespace is reserved.

MCP clients supply inline sources to `apodexis_bundle` instead of granting filesystem access. The returned source includes the selected dependencies and their tests. Check and run that source. Source positions then refer to the bundle. See [agent tools](agents.html).

# testing | Toolchain | Tests and diagnostics

A type check asks whether a program is well formed. A test asks whether a particular input has the behavior you wanted. Use both before sharing a tool.

## Executable examples

```apx
M shipping_test
F main count:i64->i64
  ? (<= count 0)
    R 0
  R (* count 3)
X boundaries
  A (= (main 0) 0)
  A (= (main 1) 3)
```

An `X` block names a test. `A` requires a true boolean. A failed assertion is a trap. Tests can exercise a helper even if it is not a valid JSON entrypoint. Save this file as `shipping.apx` and run:

```sh
bin/apodexis check shipping.apx --json
bin/apodexis test shipping.apx --json
bin/apodexis verify shipping.apx --json
```

`verify` combines formatting, checking and test results. Inspect the actual test names and statuses. Verification does not supply representative JSON inputs. Use [run](first-program.html#run-the-greeting) to check the entry boundary separately.

## Typed holes

Replace the last `R` in the function with `R _` and run `check` again. `_` marks an unfinished expression. The return type tells the compiler an `i64` belongs there. The diagnostic identifies the location and expected type. It cannot tell whether your business rule is three units per item or four. Restore the expression and rerun the tests.

## Applying repairs

A hash of exact source text and a canonical program identity answer different questions. Formatting `row.price` as `(. row price)` can preserve program identity while moving byte ranges. Apply compiler-issued edits only to the exact source they refer to, then verify again. [Structured editing](https://github.com/doesntdev/apodexis/blob/main/docs/structured-editing.md) is a separate, library-only operation on declarations.

# effects | Toolchain | Permissions and limits

A function’s types describe values. The operator decides which effects it may request and how much work it may do. Those are separate decisions.

## Host operations

Calling `fs_read`, `http_get` or `clock_ms` does not grant authority. The default authoring environment returns a typed `capability_denied` error for these operations. A broker enforces an operator-owned policy for `run --capabilities` or for a tool approved through `serve --manifest`.

```apx
M clock
F main->result i64 str
  R (clock_ms)
X denied_by_default
  A (= (main) (err "capability_denied"))
```

Tests and ordinary MCP authoring calls receive no such grants. Keep policy outside caller-controlled input. Stream I/O has separate [CLI and TCP profiles](native.html). See [operator policies](https://github.com/doesntdev/apodexis/blob/main/docs/capabilities.md) and [effect signatures](library-effects.html).

## Limits

Fuel measures charged work, not seconds. Local execution is not automatically fuel-capped. Set `--fuel`, `--max-input-bytes` and `--max-output-bytes` when you need explicit limits. Operating system limits still apply. MCP uses bounded workers. For a tool call, a limits object looks like this:

```json
{"fuel":100000,"max_input_bytes":65536,"max_output_bytes":65536}
```

## Traps

Out-of-bounds reads, arithmetic overflow, division by zero, failed assertions and exhausted budgets can terminate execution. `Z "message"` traps deliberately. You cannot match a trap with `C`. Use [results](variants.html#results) for a failure you expect callers to handle.

# native | Toolchain | Native programs

The C99 frontend uses QBE to produce native Linux x86-64 executables. Pick the profile that matches how data should enter and leave the process.

## JSON executable

```sh
bin/apodexis build examples/hello.apx -o ./hello
printf 'null\n' | ./hello
```

Use a fresh output path. The default program reads a JSON input on standard input and writes a structured execution record. It runs without the compiler, source tree or language interpreter. It still needs a compatible Linux kernel and glibc. This repository example takes zero arguments, unlike the [playground greeting](first-program.html).

## Command-line streams

`--cli` changes the entry contract to `F main args:[str]->i64`. The returned integer is an exit status. Read and write raw streams rather than the JSON envelope. The file copy example preserves arbitrary bytes.

```sh
bin/apodexis build examples/filecopy.apx --cli -o ./copy
printf 'sample' | ./copy
```

## Loopback TCP

`--server` uses the CLI signature for one invocation per connection. It provides TCP, not an HTTP parser or a public listener. To try an echo server:

```sh
bin/apodexis build examples/filecopy.apx --server -o ./echo-server
./echo-server --bind 127.0.0.1 --port 0
```

Read the assigned port from the startup record. An isolated worker handles one connection and is replaced afterwards. `--workers` controls the prepared pool. Explicit `--connections` enables client-first readiness handling. This is distinct from serving MCP tools over standard I/O. See [TCP options](https://github.com/doesntdev/apodexis/blob/main/docs/stdlib/tcp.md) and [native application profiles](https://github.com/doesntdev/apodexis/blob/main/docs/stdlib/native-applications.md).

# agents | Toolchain | Agent tools and MCP

The Model Context Protocol (MCP) lets a client use the same compiler that a person uses at the terminal. A model proposes source. The compiler reports what it accepts, where a repair belongs and which tests passed.

## Author and check

Start `bin/apx-mcp` as a stdio server in a compatible client. Discover tools and resources at connection time. `apodexis_capabilities` describes the installed build. `apodexis_lookup` takes a built-in name. `apodexis_find` searches by goal. The [client setup guide](https://github.com/doesntdev/apodexis/blob/main/docs/mcp-client-setup.md) covers configuration.

Pass complete source to `apodexis_verify`. Inspect diagnostics and [source tests](testing.html). To try a representative input once, use `apodexis_run` with the source, JSON value and [limits](effects.html#limits). A returned error variant is different from a failed execution.

## Author compactly

Read `apodexis://spec/compact` for syntax and all built-in signatures. `apodexis_lookup` resolves short names like `trim` to the canonical signature. Preserve authored text for edits: `apodexis_format` expands short forms. Check the installed server with the [native example](compact.html#verify-the-expansion) before relying on compact syntax.

## Compile once

1. Call `apodexis_compile` with the verified source. It checks tests but does not execute them. Keep the returned `artifact_id`.
2. Call `apodexis_invoke` with that ID, input and limits. Change the input and invoke again. The program is reused, not the previous answer or worker state.
3. Call `apodexis_release` when finished. The handle belongs to the session, not to a permanent registry.

## Keep a reviewed tool

The opt-in [tool library](https://github.com/doesntdev/apodexis/blob/main/docs/tool-library.md) persists versions by library and name. In contrast, [serving mode](https://github.com/doesntdev/apodexis/blob/main/docs/tool-serving.md) exposes operator-approved tools with fixed policies. A caller does not choose the grants. Neither mode is required for ordinary source checks.
