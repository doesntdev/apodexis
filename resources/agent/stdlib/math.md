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

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(decimal_round "1.025" 2 2) => "1.02"
(decimal_total ["1.50" "2"] 2) => "3.50"
```
