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

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(map_get counts "red")
(array_slice [2 3 4] 1 2) => [3 4]
(with point x=3)
(unique [2 2 1]) => [2 1]
(sort_by rows salary)
(index_by rows id)
(group_by rows team)
(filter rows active)
```
