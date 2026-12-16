# Local performance measurements

Separate studies have different source revisions and timing boundaries. Do not
combine their medians or relabel older observations as current-source results.

## Batch configuration checker — 2026-12-16 UTC

Three standalone programs read the same JSON batch, validate nested service
settings and return a report for every document. See [all three sources,
workloads, ranges and reproduction steps](../benchmarks/config_batch/README.md)
and [raw timing observations](../benchmarks/config_batch/results.json).

| Implementation | Source tokens | 5,100 documents, median ms |
| --- | ---: | ---: |
| Apodexis | 436 | 16.326 |
| Python | 604 | 38.004 |
| Java | 790 | 392.465 |

Source tokens are `o200k_base` counts of complete application files, not
model usage. The largest batch repeats 51 fixtures 100 times. Each of nine
rotated runs starts a new process, including interpreter or JVM startup and
all input and output. This measures a CLI on one Linux host, not a warmed
service or a general language ranking. All reports matched the expected values.

## Compact native authoring — 2026-12-15 UTC

**The candidate used 8.50% fewer provider output tokens than the preceding
Apodexis build, but 27.52% more than Python.** The measured accuracy target
was met. Both reduction targets were missed.

GPT-6.3 Astra (medium, Codex 0.177.4, no fallback) received the same brevity
instruction for each [matched contract](../benchmarks/token_efficiency/README.md).
Eight new utilities and two maintenance behaviors, each maintenance behavior
as both a helper edit and a full rewrite, made 12 tasks. Three rotations of
three conditions yielded 108 fresh threads, excluding the route preflight.
All 108 first submissions passed, with no retries, false passes or replay
drift. Each condition made 462 held-out calls including replays, 1,386 in all.

| Workflow | First / exact | Source | JSON answer | Provider output | Input + output | Median / mean model seconds |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Previous Apodexis | 36 / 36 | 73.47 | 85.14 | 99.03 | 9,643.44 | 3.785 / 3.856 |
| Compact Apodexis | 36 / 36 | 67.58 | 76.31 | 90.61 | 9,630.03 | 3.491 / 3.705 |
| Python 3.14 | 36 / 36 | 38.75 | 47.00 | 71.06 | 4,675.47 | 3.361 / 3.700 |

Token columns are per exact success, including all attempts. Source and
serialized answer use `o200k_base` (tiktoken 0.14.0); provider output is the
reported usage, including reasoning. Model time excludes validation. The
Apodexis lanes used each release's compact guide (4,922 and 4,917 proxy
tokens), native MCP verification and isolated execution. Python used an
import allowlist, prior knowledge and Bubblewrap. This compares workflows,
not an isolated compiler effect or a general model-speed claim.

| Whole lane | Source | JSON answer | Input | Cached input (subset) | Output | Reasoning (subset) | MCP calls during trials |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Previous | 2,645 | 3,065 | 343,599 | 9,984 | 3,565 | 120 | 744 |
| Compact | 2,433 | 2,747 | 343,419 | 15,104 | 3,262 | 143 | 744 |
| Python | 1,395 | 1,692 | 165,759 | 16,640 | 2,558 | 472 | 0 |

- Generated source fell **8.02%**, short of the 30% target. Serialized
  answers fell 10.38%. Total provider tokens fell just 0.14% because input
  dominated these short tasks. Cached tokens are a subset of input, not added again.
- The target was **20% fewer** provider output tokens than Python. Compact
  Apodexis used fewer on four tasks, not across the suite. The three
  conditions tied on accuracy, so there is no comparative repair evidence.
- Compared with the previous build, output fell on ten tasks. The full cap
  rewrite went from 258 to 172 output tokens across three repetitions. The
  ledger rose from 372 to 476; the cap helper edit rose from 139 to 147.

Protocol SHA-256: `c76bf44272d148cc2d2237687480ec3cebbee89d1f2659c96324903503e6f50b`.
Receipt seal SHA-256: `e382ad5a7384a64b07f997fe2e9976e83b839e1af657e80ec21b1555850573dd`.
Two offline audits produced identical report bytes; separate receipt accounting
confirmed trial identities, token totals and outcomes. Raw receipts stay private.

## Streaming copy memory

Local Linux x86-64, kernel 7.3.8-1-cachyos, GCC 16.2.1, 2026-12-15 UTC.
Identical `examples/filecopy.apx` compiled with `build --cli` before measurement;
no application or input-format change. Five rounds per size, rotating sizes and
alternating binary order. Each run piped bytes 0–255 repeated to size, checked
exit status, compared the entire output and recorded its SHA-256. A small C
launcher forked, executed and measured only the copy process with `wait4`
(`ru_maxrss`, KiB), not the Python coordinator. No timing claim.

| Input | b7c4505 median peak KiB | 4749522 median peak KiB |
|---|---:|---:|
| 4 MiB | 38,912 | 4,012 |
| 16 MiB | 150,444 | 4,036 |
| 32 MiB | 298,884 | 3,944 |

All 30 outputs matched. The 32 MiB median fell 98.68%; the candidate's 4 and
32 MiB peaks were within 68 KiB. The acceptance gates were >80% reduction and
<8 MiB growth respectively. `make test-stream-memory` separately checks a
64 MiB copy under a test-only 64 MiB address-space limit, framed transforms,
retained aliases, early results, errors and a 64 MiB single-invocation file
scan under an explicit host grant. Baseline hit R204 for the large copy and
scan. This is not a constant-memory guarantee for accumulating programs,
whole-document JSON or unsupported [loop shapes](stdlib/stream.md#iteration-lifetimes).

Copy executable SHA-256, baseline then candidate:
`0d8d09c3bbbb6cbc0a3a7546c307debcc3b28488d79e4b5d027f086815cfe9c8`,
`090cfa7e6fdb1bdfbf8b2a3ebf78bbf2ed8d75fb2a45718f228f77921818daa0`.
Local raw sample record SHA-256:
`1af731f94a8d6d3bfe96357f3230a87fed346b02af6295c70a7650afc4a698cd`.

## Agent documentation

**Revision note:** The following study predates the restored rules and updated
search. At `4749522`, the compact Markdown contains 286 signatures and two
examples in 15,857 bytes (4,894 `o200k_base` tokens versus 14,718 for the newline-
joined language, types and stdlib pages). These are static page counts, not a
repeat of the authoring study. No new model-quality claim is made.

On 2026-12-15 UTC we compared four ways to supply the Apodexis reference to
GPT-6.3 Astra (medium effort, Codex 0.177.4). The [frozen protocol](../benchmarks/agent_docs/README.md)
used 12 earlier tasks and six new challenges, three repetitions per condition.
One controller fetched actual MCP resources using preset public search terms;
the model did not choose the tools or topics. Adaptive also supplied contextual
compiler hints and looked up suggested signatures. Each proposal used a fresh
thread. Only public failures could trigger another proposal, up to three total.

| Reference | First pass | Final exact | Extra proposals | Mean guide tokens | Guide saved | Mean total tokens | Total saved | Median combined | Mean combined |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Full | 54/54 | 54/54 | 0 | 12,742 | — | 17,438 | — | 4.203 s | 4.928 s |
| Compact | 54/54 | 54/54 | 0 | 4,235 | 66.76% | 8,911 | 48.90% | 4.150 s | 4.415 s |
| Progressive | 51/54 | 54/54 | 4 | 2,425 | 80.97% | 7,460 | 57.22% | 3.938 s | 5.217 s |
| Adaptive | 51/54 | 54/54 | 3 | 2,393 | 81.22% | 7,345 | 57.88% | 3.926 s | 5.137 s |

Means are per scheduled trial including retries. Guide tokens use `o200k_base`
as a proxy; totals are provider-reported input plus output, not cost estimates.
Combined time sums retrieval, model and validation, excluding thread setup and
journaling. The shorter topic paths had lower medians but higher means because
of retries. These single-host observations are not a general speed comparison.

All conditions passed the original 36 trials and all 12 broken-starter trials
on the first proposal. All six first-pass misses were on the nested JSON task:
the controller fetched formats but not text. Across seven rejected proposals
the model used `starts_with` or `split` instead of their `str_` names. No
public pass failed hidden scoring. All 2,640 held-out calls, including replays,
matched their expected outputs with no replay drift. This is not evidence of
better repair performance on unseen tasks.

**Decision:** keep the full reference as the default. Compact preserved first-pass
quality but missed the 70% guide reduction target. The topic options exceeded
the target but lost first passes. The shipped server also suggests unambiguous
missing `str_` prefixes. This change and the final default guidance came after
the study; no model-performance claim is made for those changes.

The [offline scorer](../benchmarks/agent_docs/review.py) reproduced all 216
trials from 223 proposals; a second implementation checked the private receipts.
The study used collector `af0529c2414510555e7cb8ab4ce0db657fac6d82`,
protocol SHA-256 `e7bb1559263a1df18cc80b9981fab7101af93ae980587d11c3b9cf6c763ae228`
and completion SHA-256 `811f37bb27a0b845316fff773394d57601817a120e024a69cac84c3bbf948d9f`.
The receipts are not in the repository. This is an internal audit, not an
independent replication.

## GPT-6.3 Astra authoring — 2026-12-15 UTC

For the [frozen authoring protocol](../benchmarks/agent_authoring/README.md),
GPT-6.3 Astra (medium effort, Codex 0.177.4, ChatGPT login) wrote reusable
programs for eight new tasks and four maintenance tasks in three fresh contexts
per language. Every primary candidate passed its two public cases and all
unseen cases twice **on the first proposal**. The 12 extra trials on the old
compiler also passed. The 120 trials produced 69 distinct submitted texts.
This is a correctness tie, with no evidence about comparative repair quality.

| Primary workflow | First pass | Output tokens per success | Total tokens per success | Median model time |
|---|---:|---:|---:|---:|
| Apodexis `927a861` | 36/36 | 128.94 | 17,385.36 | 3.981 s |
| Python 3.14 | 36/36 | 95.92 | 4,677.33 | 3.583 s |
| JavaScript (Node 26) | 36/36 | 146.42 | 4,708.83 | 3.633 s |

On the four matched tasks, expanded Apodexis used 1,210 output tokens versus
2,423 before expansion (`3cdb1c0`). Total usage **rose** from 168,026 to
207,865. The full language, type and standard library references were supplied
to each Apodexis request, while scripts used prior training and an allowlist.
The references changed too; this is not an isolated compiler-effect estimate.
Replacing one helper instead of rewriting the full module used 498 vs 870
output tokens across six matched Apodexis edits. The controller performed
the library operations in disposable stores. No independent tool selection or
billing-rate inference was tested.

For these tiny inputs on one Ryzen 9 7900X, median retained MCP invocation
was 1.528 ms; median native compilation was separately 16.127 ms. In the
[separate cold-process pass](../benchmarks/agent_authoring/RESOURCES.md),
231 checked calls per primary language on logical CPU 23 (powersave) had median
wall times of 0.351 ms for prebuilt Apodexis, 10.071 ms for Python and 18.686 ms
for Node. Median peak child RSS was 1.824, 10.383 and 45.508 MiB respectively.
Startup, loading, I/O and serialization are included; neither compilation nor
sandbox namespace setup is timed here. These are not core speeds, persistent
service results or general rankings.

The study used 1,530 held-out executions including deterministic replays and
765 supplemental resource observations. [Offline audit](../benchmarks/agent_authoring/AUDIT.md)
requires the private evidence bundle, not included in this repository. The
collector is pinned at `67d7dffd6d08422e6acea800d01be04c09fa80a2` and the protocol
SHA-256 is `327c6e2967305e79f69ab3a0993be452e574fb8849a022e1b925eceed8f8299c`.
These are author-produced results, not an independent replication.

## Compiled MCP reuse — 2026-11-07 UTC

One unchanged `development` configuration-validator input, explicit limits and a
single persistent native MCP session. Five warmup rounds preceded 31 scored calls
per arm, with rotating order and no resampling. Every full execution record was
checked; the native validator's separate qualification has 55 cases and 13 source
tests, but this timing experiment uses only one case.

| Operation | Median ms | Min–max ms |
| --- | ---: | ---: |
| Compile | 19.371 | 18.894–20.352 |
| Cached invoke | 1.202 | 1.126–1.481 |
| Source-per-call run | 17.466 | 16.867–18.484 |

Cached invoke used 93.12% less median request time than source-per-call run on
this workload. The parent-observed timer includes request/response JSON, IPC,
server compilation or fresh restricted execution, and client decoding. Journal
flush, assertions and release are outside. Compilation remains separate; guest
work and fresh-worker overhead are not removed from invoke.

Host: AMD Ryzen 9 7900X, Linux x86-64/glibc 2.43, logical CPU 23, unchanged
performance governor. This author-produced local run is not independently
reproduced or an isolated/fixed-frequency machine. It is not a core-instruction,
whole-agent or comparative-language speed claim.

[Public source `2c589ec4d3ce`](https://github.com/doesntdev/apodexis/commit/2c589ec4d3ce2701609a090e3e6e2dda26624832) ·
[Full protocol and host/build details](../benchmarks/mcp_reuse/README.md) ·
[Original integer-nanosecond observations](../benchmarks/mcp_reuse/samples.jsonl) ·
[Results and fingerprints](../benchmarks/mcp_reuse/results.json).
`python3 benchmarks/mcp_reuse/reaggregate.py` verifies the committed aggregates
without running another timing campaign or adding a compiler dependency.

## Cross-language native snapshot — 2026-11-06

Measured 2026-11-06T14:12:54.166061+00:00. Author-produced on one host; not independently reproduced.

**The result is mixed.** Native scalar/collection/schema/inlining and JSON optimizations are now included. Array JSON pipelines are much closer to these C/Rust implementations, but core-only gaps remain substantial. C, Rust and warmed-up JavaScript lead most non-control kernels; Python still wins some record-difference measurements. Apodexis has lower one-shot latency than Python or Node here, not a general compute-speed advantage.

## Method and source

- Nine preregistered cases, five implementations, nine serial rotated rounds: 810 scored rows across steady-state and one-shot modes. Every steady-state row records both core and enclosing pipeline totals.
- Complete outputs checked on every invocation, including warmup. All 55 additional correctness and 50 wrong-output/count rejection probes passed before scoring.
- See [frozen protocol and reproduction](../benchmarks/cross_language/README.md), [all source](../benchmarks/cross_language/) and [sanitized reaggregatable observations](../benchmarks/cross_language/results.json). Native source is pinned at [`515b512857ab`](https://github.com/doesntdev/apodexis/commit/515b512857abdb08b40def66c9caa2c31167d5ac); the receipt also binds every measured source and binary by hash.
- Host: AMD Ryzen 9 7900X, Linux 7.0.0-42-generic, x86-64, glibc 2.43. Pinned logical CPU 2, unchanged powersave governor. This is not an isolated or fixed-frequency machine.
- GCC 15.2, C `-std=c99 -O3`; QBE 1.3 and default `-O2` Apodexis C runtime; Rust 1.95 release opt-level 3 with overflow checks; serde_json 1.0.153; Python 3.14.9 (GIL build, JIT off); Node 24.15.0. No forced GC.
- Fixed 1,000-call warmup policy, pilot-calibrated repetition counts frozen per case/language. Warmup is not proof of JIT-tier stabilization. Raw totals and counts remain available; min/max reveal retained noise rather than selecting the best round.
- C uses native typed kernels plus Apodexis JSON transport; Rust uses owned typed data plus serde_json; Python/JavaScript use ordinary stdlib/builtin JSON. These are representative implementations, not optimized record-holder programs or a best-C-JSON-library contest.
- C/Rust checked-i64 arithmetic is retained. Python arbitrary precision and JavaScript Number are exactly represented on the fixture domain, not equivalent arbitrary-i64 behavior. Baselines do not emulate Apodexis fuel, quotas, immutable snapshots or capability boundaries.

This source also includes the separately tested strict-JSON whitespace repair: raw NUL outside strings is rejected; escaped `\u0000` remains valid. These fresh measurements qualify that exact corrected source, not the predecessor binary. The C implementation reuses the bundled JSON transport, so its pipeline also includes the JSON fast paths.

All tables report **median [minimum–maximum]** of nine per-sample average times. They are not request-latency percentiles. Lower is better. No composite score, subtraction of controls, or cross-boundary speedup is computed.

## In-process JSON pipeline — µs/invocation

Fresh parse/typed conversion, computation, full encoding, byte-for-byte full-result verification and cleanup, including internal core clocks. Excludes imports, fixture reads, process startup, compilation, broker and OS sandbox setup. Normal GC may defer reclamation. No runner reparses encoded output inside this timer just for checking.

| Workload | Apodexis | C | Rust | Python | JavaScript |
| --- | ---: | ---: | ---: | ---: | ---: |
| Scalar control | 2.17 [2.13–2.28] | 2.17 [2.12–2.31] | 2.12 [2.10–2.29] | 4.83 [4.77–6.19] | 2.38 [2.34–2.42] |
| Numeric loop · 256 | 3.68 [3.58–3.77] | 2.29 [2.25–2.35] | 2.27 [2.18–2.33] | 11.92 [11.71–13.02] | 2.72 [2.61–2.98] |
| Numeric loop · 2,048 | 14.71 [14.62–15.22] | 3.03 [3.00–3.11] | 2.62 [2.47–2.70] | 73.61 [71.83–81.78] | 3.56 [3.50–4.56] |
| Array sum · 128 | 4.17 [4.03–4.24] | 3.77 [3.71–4.39] | 3.95 [3.89–4.23] | 15.77 [15.54–16.78] | 4.13 [4.05–4.38] |
| Array sum · 4,096 | 78.69 [76.55–88.13] | 66.77 [65.69–85.13] | 62.57 [60.65–66.35] | 371.10 [367.59–401.75] | 54.47 [52.58–62.39] |
| Build array · 256 | 5.79 [5.66–7.72] | 5.34 [5.21–6.85] | 4.18 [4.10–4.94] | 13.86 [13.74–14.63] | 4.70 [4.53–4.92] |
| Build array · 4,096 | 94.51 [93.83–98.61] | 58.66 [57.01–92.39] | 55.62 [54.82–58.91] | 168.61 [164.84–176.50] | 45.68 [43.04–53.87] |
| Record diff · 32 | 78.97 [78.30–82.32] | 14.38 [14.19–14.83] | 23.78 [23.46–24.47] | 83.95 [82.03–104.92] | 24.88 [23.84–28.40] |
| Record diff · 64 | 304.50 [292.96–314.23] | 41.28 [40.87–42.68] | 59.15 [58.35–61.29] | 258.71 [252.88–380.29] | 40.20 [37.72–41.84] |

## Instrumented core — µs/invocation

Function/entrypoint and output allocation only. Apodexis generated validation and semantic fuel remain inside; typed baseline conversion is outside. Serialization and cleanup are outside. Clock overhead dominates the scalar control (approximately a microsecond here); do not interpret it as isolated arithmetic speed or subtract it from larger workloads.

| Workload | Apodexis | C | Rust | Python | JavaScript |
| --- | ---: | ---: | ---: | ---: | ---: |
| Scalar control | 1.07 [1.04–1.12] | 1.06 [1.04–1.12] | 1.05 [1.03–1.12] | 1.16 [1.14–1.24] | 1.11 [1.09–1.13] |
| Numeric loop · 256 | 2.55 [2.49–2.66] | 1.17 [1.13–1.19] | 1.14 [1.10–1.17] | 8.13 [8.05–8.89] | 1.40 [1.34–1.52] |
| Numeric loop · 2,048 | 13.56 [13.50–14.09] | 1.93 [1.87–1.95] | 1.51 [1.35–1.57] | 69.77 [68.14–77.20] | 2.25 [2.22–2.93] |
| Array sum · 128 | 1.74 [1.69–1.78] | 1.11 [1.08–1.13] | 1.13 [1.09–1.17] | 2.38 [2.33–2.46] | 1.44 [1.41–1.53] |
| Array sum · 4,096 | 25.04 [24.53–27.15] | 1.85 [1.76–2.11] | 2.59 [2.48–2.97] | 44.42 [42.50–48.00] | 2.83 [2.72–3.11] |
| Build array · 256 | 1.94 [1.89–2.71] | 1.12 [1.10–1.26] | 1.20 [1.15–1.25] | 4.88 [4.85–5.15] | 2.21 [2.12–2.24] |
| Build array · 4,096 | 15.03 [14.74–15.86] | 1.44 [1.38–1.82] | 2.69 [2.56–3.04] | 72.39 [70.54–75.54] | 11.39 [11.00–13.42] |
| Record diff · 32 | 68.51 [67.74–71.28] | 6.08 [6.04–6.24] | 5.86 [5.80–6.00] | 58.57 [57.21–69.92] | 8.76 [8.05–11.70] |
| Record diff · 64 | 273.75 [265.27–283.98] | 25.52 [25.42–25.85] | 23.88 [23.56–25.03] | 210.95 [205.63–303.08] | 17.00 [16.01–17.94] |

## One-shot invocation — ms/process

Parent-observed taskset/spawn, stdin transfer, stdout capture and wait on prebuilt programs. Includes imports/startup, JSON and exit, not compilation. Warm OS file caches. Apodexis standard ELF retains runtime restrictions and a source/fuel/status envelope; baseline programs emit bare result values and provide no equivalent sandbox. This is practical invocation latency, not matched security work.

| Workload | Apodexis | C | Rust | Python | JavaScript |
| --- | ---: | ---: | ---: | ---: | ---: |
| Scalar control | 1.63 [1.39–1.92] | 1.08 [0.95–1.15] | 1.22 [1.09–1.37] | 16.87 [16.18–17.37] | 20.26 [18.67–23.44] |
| Numeric loop · 256 | 1.61 [1.48–2.92] | 1.11 [0.99–1.44] | 1.27 [1.14–1.34] | 16.54 [15.92–17.16] | 19.27 [18.46–20.60] |
| Numeric loop · 2,048 | 1.65 [1.38–1.96] | 1.32 [1.09–11.54] | 1.28 [1.11–1.55] | 16.79 [16.19–18.73] | 19.51 [18.81–20.77] |
| Array sum · 128 | 1.57 [1.40–1.90] | 1.21 [1.09–1.35] | 1.32 [1.12–1.70] | 16.42 [16.10–18.39] | 20.25 [19.20–21.68] |
| Array sum · 4,096 | 1.89 [1.82–2.15] | 1.39 [1.30–1.54] | 1.39 [1.36–1.46] | 17.27 [16.72–17.78] | 20.28 [19.79–21.16] |
| Build array · 256 | 1.62 [1.40–1.68] | 1.16 [0.93–1.44] | 1.26 [1.19–1.41] | 16.82 [15.81–21.29] | 21.27 [18.90–25.85] |
| Build array · 4,096 | 1.76 [1.54–2.05] | 1.49 [1.36–1.69] | 1.41 [1.32–1.63] | 16.82 [16.55–18.31] | 20.04 [19.29–21.59] |
| Record diff · 32 | 1.89 [1.73–2.51] | 1.16 [1.03–1.51] | 1.51 [1.34–1.74] | 16.84 [16.44–18.25] | 20.55 [19.76–22.98] |
| Record diff · 64 | 2.72 [2.49–3.46] | 1.32 [1.20–1.47] | 1.40 [1.25–1.68] | 17.71 [17.13–18.98] | 22.66 [20.55–24.90] |

## Previous cross-language snapshot

The [2026-11-05 observations](../benchmarks/cross_language/history/2026-11-05-results.json) are retained byte-for-byte, with their original source and timing identities. They are historical, not measurements of the new implementation; the [original methodology and tables](https://github.com/doesntdev/apodexis/blob/282d69059297f602156381547169d6cbd991a59f/docs/benchmarks.md) remain available. Do not compare absolute medians across campaigns as if they were a paired speedup experiment.

## Separate historical runtime improvement

This earlier before/after study compares Apodexis with its **previous runtime**, not another language. It uses a different harness and CPU affinity (logical CPU 23); absolute numbers must not be mixed with the cross-language campaign. The current implementation uses bounded execution-lifetime arenas and append-only builder blocks while preserving snapshots, output, canonical identity and semantic fuel.

| 4,096-element construction | Previous runtime | Arena + builder runtime |
| --- | ---: | ---: |
| In-process pipeline | 5.112 ms | 0.251 ms |
| Requested allocation | 65.20 MiB | 1.25 MiB |
| Isolated peak RSS | 67.55 MiB | 3.37 MiB |

The builder example is one predefined target among 22 workloads, not a claim of general 20× speed. Timing medians use nine rotated rounds; requested allocation is cumulative payload work, not live heap or physical RAM. RSS is a separate isolated process observation per case/version, not a timing-run high-water field or a latency percentile.

All frozen controls against the original runtime passed. Repeatedly finishing every intermediate prefix still materializes growing outputs and showed a small regression against arena-only; the design is not a universal allocation win.

See [before/after methodology](../benchmarks/runtime_memory/README.md) and [sanitized historical receipts](../benchmarks/runtime_memory/results.json). The original timed RSS observer inherited a launcher high-water floor; those fields are explicitly omitted from the public export and never used for the RSS claim.

## Reaggregate and reproduce

From a source checkout, after installing the optional benchmark-only toolchains:

```sh
python3 benchmarks/cross_language/test_results.py
python3 benchmarks/runtime_memory/test_results.py
```

This offline check reconstructs the cross-language aggregates from the committed observations and tests rejection of incomplete, duplicate, drifted or mismatched measurements. It is not a rerun of the timing campaign. To rerun the actual builds, correctness checks, warmup and measurements, follow the separate `prepare`, `measure`, `verify` commands in the [benchmark README](../benchmarks/cross_language/README.md). Results will vary across machines and system load. No compiler CI or GitHub workflow is added.

No WebAssembly/GPU, HTTP server, model/agent, network, or end-to-end task performance claim follows from these measurements.
