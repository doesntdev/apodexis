## math

Spatial functions: finite f64, radians, right handed. Vectors [f64], matrices [[f64]] by row, quaternion xyzw. Invalid shapes, domains or nonfinite results trap. Decimal functions: canonical signed decimal strings, scale 0..9, signed i64 scaled result. Modes: 0 truncate, 1 nearest ties away, 2 nearest ties to even, 3 floor. Round inputs to scale before exact-scale arithmetic. Multiply/divide truncate. Invalid decimals, scale, domain, overflow or empty statistics trap. Statistics: 1..4096 items, population unless sample specified.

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
(sin f64) -> f64  ; radians for angular operations; finite result required
(cos f64) -> f64  ; radians for angular operations; finite result required
(tan f64) -> f64  ; radians for angular operations; finite result required
(asin f64) -> f64  ; radians for angular operations; finite result required
(acos f64) -> f64  ; radians for angular operations; finite result required
(atan f64) -> f64  ; radians for angular operations; finite result required
(sqrt f64) -> f64  ; radians for angular operations; finite result required
(cbrt f64) -> f64  ; radians for angular operations; finite result required
(fabs f64) -> f64  ; radians for angular operations; finite result required
(exp f64) -> f64  ; radians for angular operations; finite result required
(exp2 f64) -> f64  ; radians for angular operations; finite result required
(log f64) -> f64  ; radians for angular operations; finite result required
(log2 f64) -> f64  ; radians for angular operations; finite result required
(log10 f64) -> f64  ; radians for angular operations; finite result required
(floor f64) -> f64  ; radians for angular operations; finite result required
(ceil f64) -> f64  ; radians for angular operations; finite result required
(round f64) -> f64  ; radians for angular operations; finite result required
(trunc f64) -> f64  ; radians for angular operations; finite result required
(sinh f64) -> f64  ; radians for angular operations; finite result required
(cosh f64) -> f64  ; radians for angular operations; finite result required
(tanh f64) -> f64  ; radians for angular operations; finite result required
(atan2 f64 f64) -> f64  ; radians, atan2(y,x)
(pow f64 f64) -> f64  ; finite result required
(hypot f64 f64) -> f64  ; finite result required
(fmod f64 f64) -> f64  ; finite result required
(fmin f64 f64) -> f64  ; finite result required
(fmax f64 f64) -> f64  ; finite result required
(clamp f64 f64 f64) -> f64  ; inclusive, ordered bounds
(lerp f64 f64 f64) -> f64  ; linear interpolation
(is_finite f64) -> bool  ; finite predicate
(vec_add [f64] [f64]) -> [f64]  ; component sum
(vec_sub [f64] [f64]) -> [f64]  ; component difference
(vec_dot [f64] [f64]) -> f64  ; inner product
(vec_distance [f64] [f64]) -> f64  ; Euclidean distance
(vec_len [f64]) -> f64  ; Euclidean length
(vec_unit [f64]) -> [f64]  ; nonzero unit direction
(vec_scale [f64] f64) -> [f64]  ; multiply by scalar
(vec_cross [f64] [f64]) -> [f64]  ; right handed 3D cross product
(mat_identity i64) -> [[f64]]  ; square identity
(mat_transpose [[f64]]) -> [[f64]]  ; rows become columns
(mat_mul [[f64]] [[f64]]) -> [[f64]]  ; row-major product
(mat_vec [[f64]] [f64]) -> [f64]  ; matrix times column vector
(mat_inverse [[f64]]) -> [[f64]]  ; square, pivoted Gauss-Jordan inverse
(quat_axis [f64] f64) -> [f64]  ; unit rotation about nonzero 3D axis in radians
(quat_euler [f64]) -> [f64]  ; radians; apply X then Y then Z
(quat_from_to [f64] [f64]) -> [f64]  ; shortest rotation between directions
(quat_mul [f64] [f64]) -> [f64]  ; Hamilton product xyzw
(quat_inv [f64]) -> [f64]  ; inverse of nonzero quaternion
(quat_rotate [f64] [f64]) -> [f64]  ; rotate 3D vector
(quat_matrix [f64]) -> [[f64]]  ; 3x3 rotation matrix
(quat_slerp [f64] [f64] f64) -> [f64]  ; normalized short arc; 0..1
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(decimal_round "1.025" 2 2) => "1.02"
(decimal_total ["1.50" "2"] 2) => "3.50"
```
