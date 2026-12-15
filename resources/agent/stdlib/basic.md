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

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
P out value
```
