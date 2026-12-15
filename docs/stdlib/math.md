# Math group (140–169)

These native builtins operate on decimal strings, never binary floating point. They
use libc only (no libm). A valid decimal has an optional `-`, canonical integer
part (`0` or a nonzero digit followed by digits), and optionally `.` plus 1–9
digits. Leading `+`, whitespace, exponent notation, leading zeroes and trailing
characters are rejected. Inputs may use insignificant trailing fractional zeroes.

Scales are integer counts from 0 through 9. For arithmetic/statistics operations
with a scale, each input must be exactly representable at that scale; a value with
nonzero excess fractional digits traps rather than being silently truncated.
Results are fixed-scale strings (`3.50` at scale 2; integer output at scale 0).
Every returned scaled coefficient must fit signed 64-bit. Intermediate arithmetic
is checked; overflow traps. No operation coerces an f64.

Rounding modes used by `decimal_round`, `decimal_sqrt`, `decimal_mean`, variance,
standard deviation, mean absolute deviation and reciprocal are:

| Mode | Meaning |
|---|---|
| 0 | Toward zero (also multiplication/division's fixed policy) |
| 1 | Nearest, ties away from zero |
| 2 | Nearest, ties to even |
| 3 | Toward negative infinity |

## Builtins

| Opcode | Name | Signature | Behavior |
|---:|---|---|---|
| 140 | `decimal_add` | str, str, i64 -> str | Exact addition at requested scale. |
| 141 | `decimal_sub` | str, str, i64 -> str | Exact subtraction at requested scale. |
| 142 | `decimal_mul` | str, str, i64 -> str | Product, truncated toward zero at requested scale. |
| 143 | `decimal_div` | str, str, i64 -> str | Quotient, truncated toward zero; zero denominator traps. Round separately with opcode 144 if needed. |
| 144 | `decimal_round` | str, i64 scale, i64 mode -> str | Rescale a decimal with explicit rounding. |
| 145 | `decimal_sqrt` | str, i64 scale, i64 mode -> str | Nonnegative square root, rounded to scale; negative domain traps. |
| 146 | `decimal_pow` | str, i64 exponent, i64 scale -> str | Integer power, exponent 0..18; intermediates truncate toward zero. |
| 147 | `decimal_mean` | [str], i64 scale, i64 mode -> str | Arithmetic mean. |
| 148 | `decimal_variance` | [str], i64 scale, i64 mode -> str | Population variance. |
| 149 | `decimal_stddev` | [str], i64 scale, i64 mode -> str | Population standard deviation via integer square root. |
| 150 | `decimal_median` | [str], i64 scale -> str | Median; even-size midpoint truncates toward zero. |
| 151 | `decimal_range` | [str], i64 scale -> str | Largest minus smallest value. |
| 152 | `decimal_compare` | str, str -> i64 | Returns -1, 0, or 1. |
| 153 | `decimal_abs` | str, i64 scale -> str | Absolute value. |
| 154 | `decimal_negate` | str, i64 scale -> str | Negation. |
| 155 | `decimal_quantize` | str, i64 scale, i64 mode -> str | Explicit-mode rounding/rescaling (same semantics as 144). |
| 156 | `decimal_percent` | str, str, i64 scale -> str | First value × percentage ÷ 100; truncated toward zero. |
| 157 | `decimal_clamp` | str, str, str -> str | Clamp to inclusive bounds; preserves the greatest input fractional precision. |
| 158 | `decimal_reciprocal` | str, i64 scale, i64 mode -> str | 1 ÷ value with explicit rounding. |
| 159 | `decimal_square` | str, i64 scale -> str | Square at requested scale; truncated toward zero. |
| 160 | `decimal_cube` | str, i64 scale -> str | Cube at requested scale; truncated toward zero. |
| 161 | `decimal_total` | [str], i64 scale -> str | Bounded array total. |
| 162 | `decimal_mean_abs_deviation` | [str], i64 scale, i64 mode -> str | Mean absolute deviation from the exact mean, rounded once. |
| 163 | `decimal_sample_variance` | [str], i64 scale, i64 mode -> str | Sample variance with n−1 divisor; requires at least two values. |
| 164 | `decimal_quantize_mode` | str, i64 scale, i64 mode -> str | Explicit-mode rescaling (same semantics as 144). |
| 165 | `decimal_sign` | str -> i64 | Returns -1, 0, or 1. |
| 166 | `decimal_is_zero` | str, i64 scale -> bool | True when the decimal is zero. |
| 167 | `decimal_sum` | [str], i64 scale -> str | Alias of `decimal_total`. |
| 168 | `decimal_is_negative` | str -> bool | True for values below zero. |
| 169 | `decimal_hypot` | str, str, i64 scale -> str | sqrt(x²+y²), integer-root truncated at scale. |

Statistics accept 1–4096 decimal strings. Empty input, an invalid scale/mode,
malformed decimal, unrepresentable input scale, division by zero, negative square
root, invalid bounds, exponent outside 0..18 and any result/intermediate overflow
are terminal runtime traps (not `result` values). Arithmetic and square root are
checked fixed-point operations; no NaN or infinity representation exists. Calls
charge fuel per decimal string (at least one unit) and one unit per statistics
item; their loops and allocations are bounded.

## Examples and tests

`examples/stdlib/math.apx` totals an array of decimal amounts at scale 2. Its tests cover
fixed-scale arithmetic, a 1/3 quotient, ties-away/ties-even/floor rounding,
sqrt, mean/variance/standard deviation, singleton statistics and sign/clamp
boundaries. The optional `tests/test_data_interop.py` compares results against
independent decimal arithmetic and verifies native errors, including overflow.
