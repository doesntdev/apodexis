# Batch configuration checker

Three complete command-line programs read a UTF-8 JSON array of configuration **strings** on stdin and return one JSON array of reports in input order. A bad configuration gets an error report without interrupting the batch. All three implementations check the same nested fields, types and service rules against the same fixtures. No model or network calls.

## Source size

| Implementation | Nonblank lines | UTF-8 bytes | Source tokens |
| --- | ---: | ---: | ---: |
| [Apodexis](validator.apx) | 40 | 1,429 | 436 |
| [Python](validator.py) | 59 | 2,396 | 604 |
| [Java](Validator.java) | 68 | 3,618 | 790 |

The Apodexis implementation uses 27.8% fewer source tokens than this Python implementation and 44.8% fewer than this Java implementation. Its typed JSON decoder checks the declared schema and reports structural errors. The Python and Java programs use standard JSON parsing and Jackson respectively, plus explicit checks to produce the required diagnostics. Other implementations and libraries can change the result. This is one self-contained utility, not a comparison of full software stacks or model output.

## Fresh process time

Median milliseconds per batch [minimum–maximum], nine runs per cell. This includes starting the process, reading input, validating every configuration, writing all reports and exiting. It does **not** measure warm services. In particular, Java starts a new JVM and loads Jackson for each batch.

| Documents | Apodexis | Python | Java |
| ---: | ---: | ---: | ---: |
| 1 | 1.703 [1.672–1.725] | 13.005 [12.671–13.351] | 202.000 [198.341–206.618] |
| 51 | 1.849 [1.677–1.891] | 13.338 [12.535–13.548] | 220.904 [212.548–229.858] |
| 5,100 | 16.326 [15.973–16.764] | 38.004 [37.462–38.543] | 392.465 [386.234–405.121] |

All 81 scored invocations and 27 warmups returned exactly the expected structured output. The largest case repeats 51 fixtures 100 times, not 5,100 distinct inputs. Report count, order, JSON types and every value are checked. No timing samples were discarded. See the [observations, environment and hashes](results.json). This was a single-host experiment, not independently reproduced.

Measured 2026-12-16 UTC on a Ryzen 9 7900X, Linux x86-64, glibc 2.44, logical CPU 2 with the existing powersave governor. [Apodexis compiler source](https://github.com/doesntdev/apodexis/tree/2b57bfb6243a7f3f25b5e9761f7fd4a6655eb603), default C99/QBE CLI build; CPython 3.14.10 with stdlib `json`; OpenJDK 17.0.21.1 with Jackson 2.11.1. Only the Apodexis worker uses the native restricted launcher. Each program handles the tested cases with its own parsing and memory strategy; they do not offer identical safety or resource guarantees.

## Protocol (set before collecting times)

Use the [existing service rules](../../docs/config-validator.md#configuration-contract) and the independently checked-in [fixture expectations](../../examples/config-validator/cases.json). The corpus includes exact nested fields and types, missing/extra keys, escaped duplicate keys, numeric bounds, malformed JSON, Unicode, whitespace, and accumulated errors. Of 55 cases, all 51 with `expected_output` belong to the report contract; the four tests of the Apodexis sandbox or outer ABI have no validation report and are not comparable. The outer array is valid by contract. This is not an equivalence claim for all possible inputs, parser error precedence, worker policies or I/O limits.

Score the first valid document alone, the 51-report batch, and 100 copies of the batch (5,100 reports). Use the same inputs and outputs in all lanes, including malformed documents. Compile before sampling. Warm the OS file cache with three fresh invocations per case and language, then make nine serial measurements per cell. Rotate case and language order, with the launcher and child pinned to one CPU. Time spawn, full standard I/O and exit including the Python interpreter and JVM startup. Check complete JSON values including types and list order after timing. No reused JVM, in-process throughput, compilation or sandbox equivalence claim. This is an end-user comparison of short-lived tools, not a language ranking.

Count the entire UTF-8 application file once, including entry point, imports, whitespace and final newline, excluding external libraries, runtime, compiler, test harness and build dependencies for all three. Report bytes, nonblank lines and `o200k_base` tokens (tiktoken 0.14.0). These are the sizes of specific written implementations, not model output, minimum possible source sizes or codebase-scale projections. Keep all implementations and results, including losses. No dependencies are added to the language build.

## Reproduce

From the repository root on Linux, set `APX` to the absolute path of the built `bin/apodexis`, `JAVA_HOME` to a JDK 17 directory, `PYTHON_BIN` to the CPython under test, and `JACKSON` to the colon-separated absolute paths of Jackson annotations, core and databind JARs. These are optional benchmark dependencies. The recorded library hashes identify the local versions; use current patched dependencies for new applications. Use a separate Python with `tiktoken==0.14.0` and cached `o200k_base` for the controller. Pick a permitted idle CPU. Use a new output directory, never overwrite the checked-in results.

```sh
B=benchmarks/config_batch
mkdir -p .local
export BATCH_BUILD="$(mktemp -d "$PWD/.local/validator.XXXXXXXX")"
"$APX" build "$B/validator.apx" --cli -o "$BATCH_BUILD/validator"
"$JAVA_HOME/bin/javac" -encoding UTF-8 -cp "$JACKSON" -d "$BATCH_BUILD" "$B/Validator.java"
python3 -B "$B/test_batch.py" -v
python3 -B "$B/measure.py" measure "$BATCH_BUILD/run" 2
python3 -B "$B/measure.py" verify "$BATCH_BUILD/run/results.json"
```

For offline reaggregation of the published run alone: `python3 -B benchmarks/config_batch/measure.py verify benchmarks/config_batch/results.json`. No JDK or rebuild is needed for that command. The protocol digest binds the input/expected digests, sources and toolchain; verification checks the schedule, every recorded output digest and all reported medians. It cannot establish timing on a different host.
