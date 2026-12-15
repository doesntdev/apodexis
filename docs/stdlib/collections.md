# Collections and record indexing

For one result per selected item, `R [E n xs ? (> n 0) : (* n 2)]`
evaluates the array once and checks the filter before doubling each match.
Return an array or bind an explicitly typed array local. For a left fold,
`R [fold acc 1 n xs : (* acc n)]` returns the seed on empty input.
Use a final return for a fold. These are frontend forms, not library calls.
See `examples/compact_pipeline.apx` for a complete module.

`examples/stdlib/collections.apx` filters active members and groups them by team,
with stable score order inside each team. For example, the input
`[{"id":"a","team":"blue","score":9,"active":true},{"id":"b","team":"blue","score":2,"active":false}]`
returns `{"blue":[{"id":"a","team":"blue","score":9,"active":true}]}`.

```apodexis
F active row:Member->bool
  R row.active

F main rows:[Member]->map [Member]
  R (group_by (sort_by (filter rows active) score) team)
```

The `filter` operand must name a function taking the exact array element type
and returning `bool`. It is a static reference, not a closure or a variable.
The input is evaluated once. The native loop visits elements in order, charges
loop fuel and calls the predicate once per element. All normal predicate
traps, fuel charges, host policy and depth checks apply. Structured editing
tracks predicate references even when the name is also a field name.

- `sort` and `sort_by` use stable ascending order. Scalar keys are `i64`,
  finite `f64`, `bool` (false first) or `str` (unsigned UTF-8 bytes). `unique`
  keeps first occurrences, in original order. `min` and `max` return `none`
  for empty arrays and `some` otherwise. `sum` uses left-to-right checked
  integer or finite floating addition with a typed zero for empty arrays.
- `reverse` creates a new array. `contains` uses structural equality. For
  record keys use an identifier or a string literal, not a computed name.
- `index_by` returns `result map Row str` and rejects duplicate string keys
  with `duplicate_key`. `group_by` returns `map [Row]` preserving the original
  order in each group. Key iteration remains sorted. See the full indexed
  reconciliation example in `examples/stdlib/rowdiff_indexed.apx`.
- For sequential inserts, start `L b (buf map i64 capacity)` and use
  `S b (map_push b key value)`. This appends singleton maps to a bounded local
  builder. `map_finish` sorts and materializes the entries once per call,
  returning `ok` with the map or `err duplicate_key`. If ordinary `push` was
  used with a non-singleton map, `map_finish` returns `err expected_singleton`.
  `finish` still exposes the underlying array of maps. Old builder snapshots
  remain valid, including when branches diverge.

Ordering charges collection traversal plus each key comparison and units for
long strings. This is a deterministic work budget, not a wall-clock estimate.
Existing declarations take precedence over added names; rename a conflicting
helper before using the new builtin in that module.
