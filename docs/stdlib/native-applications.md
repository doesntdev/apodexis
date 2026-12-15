# Native applications and numeric data

## Build and run

```sh
bin/apodexis build examples/filecopy.apx --cli -o ./copy
./copy --help
./copy --input input.bin --output new.bin
printf 'data' | ./copy
```

`--cli` is opt-in at build time. It requires `F main args:[str]->i64` (parameter name arbitrary). The [TCP server profile](tcp.md) is separate. Without either flag, builds use the legacy JSON ABI. The standalone ELF contains QBE-generated code, the ordinary value runtime and a native launcher. It requires Linux x86-64, glibc including libm, seccomp, and `close_range`. No compiler or interpreter is started. The build receipt includes `profile: cli-v1` for CLI images. The source hash identifies code, not the profile or linked libraries; pin the produced program SHA-256 for distribution.

The launcher consumes `--input PATH` and `--output PATH` once each, until an optional `--`; the remaining UTF-8 arguments, excluding argv[0], reach `main`. Hyphen or omission selects standard streams. Source code cannot choose a path or grant itself an effect. Named input must be a regular file; a final symlink is refused. Named output is an anonymous inode (`O_TMPFILE`, mode 0600 subject to umask) linked by a trusted supervisor only after the worker exits successfully. The destination must not exist. This requires a supporting filesystem; use stdout redirection on other filesystems. No directory fsync or power-loss durability is promised. Redirected stdout is immediate and cannot be rolled back. Treat path arguments as operator input, including paths passed through automation.

`cli_read n` takes a positive byte count and returns `result [i64] str`; short reads are allowed (up to 64 KiB per call), empty success means EOF. `cli_write bytes`, `cli_print text` (stdout) and `cli_error text` (stderr) return 0 on success. Data writes are byte-exact, with no implicit lines. Errors return nonzero; output errors invalidate a successful application exit. Outside CLI and TCP images reads return `err capability_denied` and writers return 77, never control-channel text. Ordinary JSON and hosted worker execution remain distinct. No change to file/network/process permissions for authored source.

`examples/filecopy.apx` can process a stream larger than available memory. In eligible `W` and `E` loops the compiler preserves live chunks and other carried values, then releases temporary storage at each completed iteration. `cli_write` validates the entire byte array before sending it in bounded blocks. It never invalidates its input. A loop that saves all chunks, touches a pre-existing builder, or carries complex graphs can still consume memory proportional to the input. See [stream lifetimes](stream.md#iteration-lifetimes).

Exit 0–255 is the application's status; the runtime uses 64 for bad launcher options, 66 for unreadable input, 70 for traps (including invalid UTF-8 argv or status), 71 for startup, 73 for named publication and 74 for I/O. Signals follow Linux semantics. Standard descriptors missing on launch are connected to `/dev/null`. No new resource ceilings or ambient access are introduced.

## Standard library

`examples/stdlib/spatial.apx` demonstrates the numeric API. Radians, finite binary64, row-major matrices multiplying column vectors, right-handed rotations. Vectors are nonempty `[f64]`; dimensions must agree. Matrices are rectangular `[[f64]]`; inversion uses partial pivoting and rejects zero pivots. A poorly conditioned matrix can lose accuracy. Quaternion `[x,y,z,w]` uses Hamilton product (right rotation first), XYZ Euler application and short-arc SLERP. Rotation operations normalize their inputs. Invalid sizes, zero directions, nonfinite numeric inputs or results and domain errors trap (`is_finite` is a predicate). Transcendentals use the platform libm; not guaranteed bit-identical across platforms.

`examples/stdlib/wire.apx` demonstrates little- and big-endian u16, u32, i32, i64, f32 and f64. Float packers accept arrays, integer packers scalars; unpackers read one value from a byte offset. Narrowing to f32 rounds; out-of-range values, nonfinite floats and invalid fields trap. `bytes_join` concatenates validated byte arrays. `json_members` and `json_elements` return a map or array of independently encoded JSON values. `json_object` and `json_array` validate and combine those fragments; keys are sorted, so whitespace and spelling need not survive. Invalid JSON traps. Use the existing typed JSON decode operations for recoverable data errors.

See `resources/stdlib.md` for signatures. From a source checkout, `make test-native-cli` exercises the file copy, spatial and wire examples and runs the Python 3 process-level checks. No Python installation is needed to compile or run CLI applications.
